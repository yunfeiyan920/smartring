#include "dht11.h"
#include "usart.h"
#include "systick.h"

/* 最近一次读到的温湿度 */
uint8_t g_dht_humi_int = 0;
uint8_t g_dht_humi_dec = 0;
int8_t  g_dht_temp_int = 0;
int8_t  g_dht_temp_dec = 0;
uint8_t g_dht_valid    = 0;

/* ===== 为什么借 TIM2 当 1us 计数器 =====
 * DHT11 的时序是微秒级的（80us 低、80us 高，26~28us 表示 0，70us 表示 1），
 * 而 SysTick 已经是 1ms 心跳，用它量 26us 和 70us 分辨不出来。
 * TIM2 现在没人用（上一版已经把它从时基里撤下来了），
 * 这里只当"跑表"用：72MHz/72 = 1MHz，一个计数正好 1us，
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

/* 微秒级忙等：只给 DHT11 的起始信号用，不依赖 SysTick */
static void DHT11_DelayUs(uint16_t us)
{
    uint16_t start = DHT11_Now();

    while ((uint16_t)(DHT11_Now() - start) < us)
    {
    }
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

uint8_t DHT11_Read(void)
{
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    uint8_t i;
    uint8_t j;
    uint8_t bit;
    uint8_t byte;

    /* 1) 主机拉低总线 >= 18ms 作为起始信号（DHT11 要求最短 18ms） */
    DHT11_PinOutput();
    GPIO_ResetBits(DHT11_PORT, DHT11_PIN);
    DHT11_DelayUs(20000);

    /* 2) 释放总线：先输出高再切成输入，靠上拉电阻把线拉高 */
    GPIO_SetBits(DHT11_PORT, DHT11_PIN);
    DHT11_PinInput();

    /* 3) 从机应答：拉低 80us，再拉高 80us */
    if (!DHT11_WaitLevel(0, 100))
    {
        return DHT11_ERR_NO_RESP;       /* 一直没被拉低 → 传感器不在/没接好 */
    }

    if (!DHT11_WaitLevel(1, 100))
    {
        return DHT11_ERR_TIMEOUT;
    }

    if (!DHT11_WaitLevel(0, 100))
    {
        return DHT11_ERR_TIMEOUT;
    }

    /* 4) 连续读 40 bit：5 个字节，高位先出 */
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

    /* 5) 校验：前 4 字节之和的低 8 位 == 第 5 字节 */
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

/* ---- 串口打印用的小工具：整数转字符，避免引 printf（省 Flash） ---- */
static void DHT11_SendInt(uint32_t v)
{
    char buf[8];
    uint8_t i = 0;

    if (v == 0)
    {
        USART_SendByte('0');
        return;
    }

    while (v > 0 && i < 8)
    {
        buf[i] = (char)('0' + (v % 10));
        v /= 10;
        i++;
    }

    while (i > 0)
    {
        i--;
        USART_SendByte((uint8_t)buf[i]);
    }
}

static void DHT11_SendNum1(int8_t int_part, int8_t dec_part)
{
    uint8_t d = (uint8_t)dec_part;

    if (int_part < 0)
    {
        USART_SendByte('-');
        int_part = (int8_t)(-int_part);
    }

    DHT11_SendInt((uint32_t)int_part);

    if (d > 9)
    {
        d = (uint8_t)(d % 10);
    }

    USART_SendByte('.');
    DHT11_SendInt((uint32_t)d);
}

/* 读一次并打印到上位机 */
void DHT11_Report(void)
{
    uint8_t err = DHT11_Read();

    if (err == DHT11_OK)
    {
        USART_SendString("[DHT11] Temp=");
        DHT11_SendNum1(g_dht_temp_int, g_dht_temp_dec);
        USART_SendString(" C  Humi=");
        DHT11_SendNum1((int8_t)g_dht_humi_int, (int8_t)g_dht_humi_dec);
        USART_SendString(" %RH\r\n");
        return;
    }

    if (err == DHT11_ERR_NO_RESP)
    {
        USART_SendString("[DHT11] no response: check DHT11 on PE6\r\n");
    }
    else if (err == DHT11_ERR_TIMEOUT)
    {
        USART_SendString("[DHT11] read timeout\r\n");
    }
    else
    {
        USART_SendString("[DHT11] checksum error\r\n");
    }
}

/* 主循环里调用：每 2s 自动读一次并打印，不占用中断 */
void DHT11_Task(void)
{
    static uint32_t s_last_ms = 0;

    if ((uint32_t)(g_ms_tick - s_last_ms) < DHT11_PERIOD_MS)
    {
        return;
    }

    s_last_ms = g_ms_tick;
    DHT11_Report();
}

void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE, ENABLE);

    /* 平时就是上拉输入，总线空闲为高 */
    GPIO_InitStruct.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStruct);

    DHT11_MicroTimer_Init();
}
