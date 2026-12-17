#include "dht11.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/* 最近一次读到的温湿度 */
uint8_t g_dht_humi_int = 0;
uint8_t g_dht_humi_dec = 0;
int8_t  g_dht_temp_int = 0;
int8_t  g_dht_temp_dec = 0;
uint8_t g_dht_valid    = 0;

/* 总线互斥：温湿度任务每 2s 读一次，串口任务发 '6' 也想读，
 * 两个任务不能同时动同一根单总线，所以用互斥锁排队
 */
static SemaphoreHandle_t s_dht_mutex = NULL;

/* ===== 为什么借 TIM2 当 1us 计数器 =====
 * DHT11 的时序是微秒级的（80us 低、80us 高，26~28us 表示 0，70us 表示 1），
 * 而 FreeRTOS 的节拍是 1ms，用它量不出 26us 和 70us 的区别。
 * TIM2 现在没人用，这里只当"跑表"：72MHz/72 = 1MHz，一个计数正好 1us，
 * 不开中断、只读 CNT，不打断任何东西。
 */
#define DHT11_TIM          TIM2
#define DHT11_TIM_CLK      RCC_APB1Periph_TIM2

static void DHT11_MicroTimer_Init(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStruct;

    RCC_APB1PeriphClockCmd(DHT11_TIM_CLK, ENABLE);

    TIM_TimeBaseStruct.TIM_Prescaler     = 72 - 1;      /* 72MHz / 72 = 1MHz，1 计数 = 1us */
    TIM_TimeBaseStruct.TIM_Period        = 0xFFFF;      /* 自由跑，65.5ms 回绕一次 */
    TIM_TimeBaseStruct.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseStruct.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(DHT11_TIM, &TIM_TimeBaseStruct);
    TIM_Cmd(DHT11_TIM, ENABLE);
}

/* 当前微秒计数（16 位，差值用 (uint16_t) 相减就自动处理回绕） */
static uint16_t DHT11_Now(void)
{
    return (uint16_t)DHT11_TIM->CNT;
}

/* ---- 引脚方向切换：主机发信号时是推挽输出，读数据时是上拉输入 ---- */
static void DHT11_PinOutput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

static void DHT11_PinInput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;   /* 板上还有 4.7k 外部上拉，双保险 */
    GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

static uint8_t DHT11_Level(void)
{
    return (uint8_t)GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN);
}

/* 等总线变成 level（0/1），超时 timeout_us 就返回 0 */
static uint8_t DHT11_WaitLevel(uint8_t level, uint16_t timeout_us)
{
    uint16_t start = DHT11_Now();

    while (DHT11_Level() != level)
    {
        if ((uint16_t)(DHT11_Now() - start) > timeout_us)
        {
            return 0;
        }
    }

    return 1;
}

/* 读一个 bit：每次都是"50us 低电平 + 高电平"，高电平 26~28us 是 0，70us 是 1 */
static uint8_t DHT11_ReadBit(uint8_t *bit)
{
    uint16_t start;
    uint16_t width;

    if (!DHT11_WaitLevel(1, 100))       /* 等 50us 低电平结束（上升沿） */
    {
        return 0;
    }

    start = DHT11_Now();                /* 高电平开始计时 */

    if (!DHT11_WaitLevel(0, 150))       /* 等这个高电平结束 */
    {
        return 0;
    }

    width = (uint16_t)(DHT11_Now() - start);
    *bit  = (width > 45) ? 1 : 0;       /* 45us 是 0/1 的分界线 */

    return 1;
}

/* 应答 + 40 bit + 校验：这一段必须在"没有任务切换"的情况下跑完，
 * 所以调用它前后由 DHT11_ReadOnce 负责 vTaskSuspendAll / xTaskResumeAll
 */
static uint8_t DHT11_ReadFrames(void)
{
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    uint8_t i;
    uint8_t j;
    uint8_t bit;
    uint8_t byte;

    /* 从机应答：拉低 80us，再拉高 80us */
    if (!DHT11_WaitLevel(0, 100))
    {
        return DHT11_ERR_NO_RESP;
    }

    if (!DHT11_WaitLevel(1, 100))
    {
        return DHT11_ERR_TIMEOUT;
    }

    if (!DHT11_WaitLevel(0, 100))
    {
        return DHT11_ERR_TIMEOUT;
    }

    /* 连续读 40 bit：5 个字节，高位先出 */
    for (i = 0; i < 5; i++)
    {
        byte = 0;

        for (j = 0; j < 8; j++)
        {
            if (!DHT11_ReadBit(&bit))
            {
                return DHT11_ERR_TIMEOUT;
            }

            byte = (uint8_t)((byte << 1) | bit);
        }

        buf[i] = byte;
    }

    /* 校验：前 4 字节之和的低 8 位 == 第 5 字节 */
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return DHT11_ERR_CHECK;
    }

    g_dht_humi_int = buf[0];
    g_dht_humi_dec = buf[1];
    g_dht_temp_int = (int8_t)buf[2];
    g_dht_temp_dec = (int8_t)buf[3];
    g_dht_valid    = 1;

    return DHT11_OK;
}

static uint8_t DHT11_ReadOnce(void)
{
    uint8_t err;

    /* 1) 起始信号：主机拉低总线 >= 18ms。
     *    这里用 vTaskDelay 而不是死等 —— 20ms 里 CPU 去跑别的任务，
     *    总线照样被拉低，回来正好满足 DHT11 的时间要求。
     */
    DHT11_PinOutput();
    GPIO_ResetBits(DHT11_PORT, DHT11_PIN);
    vTaskDelay(pdMS_TO_TICKS(20));

    /* 2) 释放总线：先输出高再切成输入，靠上拉电阻把线拉高 */
    GPIO_SetBits(DHT11_PORT, DHT11_PIN);
    DHT11_PinInput();

    /* 3) 应答和 40 bit 数据一共约 4ms，时序紧（26us / 70us 之差），
     *    挂起调度器，避免别的任务（尤其是要打印一串字符的串口任务）
     *    在这 4ms 里插进来把时序拖歪。
     *    注意：挂起调度器不影响中断，串口收到的字节照样进队列，不会丢。
     */
    vTaskSuspendAll();
    err = DHT11_ReadFrames();
    (void)xTaskResumeAll();

    return err;
}

/* 对外接口：加锁后读，两个任务同时要读也不会打架 */
uint8_t DHT11_Read(void)
{
    uint8_t err;

    if (s_dht_mutex != NULL)
    {
        (void)xSemaphoreTake(s_dht_mutex, portMAX_DELAY);
    }

    err = DHT11_ReadOnce();

    if (s_dht_mutex != NULL)
    {
        (void)xSemaphoreGive(s_dht_mutex);
    }

    return err;
}

/* ---- 拼字符串的小工具：不引 printf（省 Flash），也保证一行只发一次 ---- */
static char *DHT11_PutStr(char *p, const char *s)
{
    while (*s != '\0')
    {
        *p = *s;
        p++;
        s++;
    }

    return p;
}

static char *DHT11_PutInt(char *p, uint32_t v)
{
    char tmp[8];
    uint8_t i = 0;

    if (v == 0)
    {
        *p = '0';
        return p + 1;
    }

    while (v > 0 && i < 8)
    {
        tmp[i] = (char)('0' + (v % 10));
        v /= 10;
        i++;
    }

    while (i > 0)
    {
        i--;
        *p = tmp[i];
        p++;
    }

    return p;
}

/* 整数 + 一位小数，例如 25.3 */
static char *DHT11_PutNum1(char *p, int8_t int_part, int8_t dec_part)
{
    uint8_t d = (uint8_t)dec_part;

    if (int_part < 0)
    {
        *p = '-';
        p++;
        int_part = (int8_t)(-int_part);
    }

    p = DHT11_PutInt(p, (uint32_t)int_part);

    if (d > 9)
    {
        d = (uint8_t)(d % 10);
    }

    *p = '.';
    p++;
    p = DHT11_PutInt(p, (uint32_t)d);

    return p;
}

/* 读一次并打印到上位机：整行先拼进 buf，再一次性发出，
 * 这样不会和串口任务的回显互相插字
 */
void DHT11_Report(void)
{
    char    line[48];
    char   *p = line;
    uint8_t err = DHT11_Read();

    if (err == DHT11_OK)
    {
        p = DHT11_PutStr(p, "[DHT11] Temp=");
        p = DHT11_PutNum1(p, g_dht_temp_int, g_dht_temp_dec);
        p = DHT11_PutStr(p, " C  Humi=");
        p = DHT11_PutNum1(p, (int8_t)g_dht_humi_int, (int8_t)g_dht_humi_dec);
        p = DHT11_PutStr(p, " %RH\r\n");
    }
    else if (err == DHT11_ERR_NO_RESP)
    {
        p = DHT11_PutStr(p, "[DHT11] no response: check DHT11 on PE6\r\n");
    }
    else if (err == DHT11_ERR_TIMEOUT)
    {
        p = DHT11_PutStr(p, "[DHT11] read timeout\r\n");
    }
    else
    {
        p = DHT11_PutStr(p, "[DHT11] checksum error\r\n");
    }

    *p = '\0';
    USART_SendString(line);
}

/* ===== 任务 5：温湿度采集 =====
 * 上电先睡 500ms，让串口把开机说明打印完再出第一行数据；
 * 之后每 2s 读一次、打印一行。读的时候约 24ms（20ms 在延时里睡觉），
 * 其它任务照常运行。
 */
void DHT11_Task(void *pvParameters)
{
    (void)pvParameters;

    vTaskDelay(pdMS_TO_TICKS(500));

    for (;;)
    {
        DHT11_Report();
        vTaskDelay(pdMS_TO_TICKS(DHT11_PERIOD_MS));
    }
}

void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    s_dht_mutex = xSemaphoreCreateMutex();

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE, ENABLE);

    /* 平时就是上拉输入，总线空闲为高 */
    GPIO_InitStruct.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStruct);

    DHT11_MicroTimer_Init();
}
