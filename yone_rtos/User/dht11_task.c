#include "app_config.h"
#include "bsp_dht11.h"
#include "bsp_usart.h"

/* 自动采集周期；两次采集之间至少隔 1s（DHT11 手册要求） */
#define DHT11_PERIOD_MS     ( 2000 )
#define DHT11_MIN_GAP_MS    ( 1000 )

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
    char    tmp[8];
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

/* 读一次并打印到串口调试助手：整行先拼进 buf 再一次性发，
 * 这样不会和串口任务的回显互相插字
 */
static void DHT11_TaskReport(void)
{
    char      line[48];
    char     *p = line;
    uint8_t   humi_int = 0;
    uint8_t   humi_dec = 0;
    int8_t    temp_int = 0;
    int8_t    temp_dec = 0;
    uint8_t   err;
    APP_Env_t env;

    err = BSP_DHT11_Read(&humi_int, &humi_dec, &temp_int, &temp_dec);

    /* 不管成功失败，都往液晶那边送一份：gui_task 只会重画数值区，
     * 队列深度 1 + xQueueOverwrite，永远是"最新一次"
     */
    env.temp_int = temp_int;
    env.temp_dec = (uint8_t)temp_dec;
    env.humi_int = humi_int;
    env.humi_dec = humi_dec;
    env.err      = err;

    if (g_gui_queue != NULL)
    {
        (void)xQueueOverwrite(g_gui_queue, &env);
    }

    if (err == BSP_DHT11_OK)
    {
        p = DHT11_PutStr(p, "[DHT11] Temp=");
        p = DHT11_PutNum1(p, temp_int, temp_dec);
        p = DHT11_PutStr(p, " C  Humi=");
        p = DHT11_PutNum1(p, (int8_t)humi_int, (int8_t)humi_dec);
        p = DHT11_PutStr(p, " %RH\r\n");
    }
    else if (err == BSP_DHT11_ERR_NO_RESP)
    {
        p = DHT11_PutStr(p, "[DHT11] no response: check DHT11 on PE6\r\n");
    }
    else if (err == BSP_DHT11_ERR_TIMEOUT)
    {
        p = DHT11_PutStr(p, "[DHT11] read timeout\r\n");
    }
    else
    {
        p = DHT11_PutStr(p, "[DHT11] checksum error\r\n");
    }

    *p = '\0';
    BSP_USART_SendString(line);
}

/* ===== 任务 5：温湿度采集 =====
 * 平时每 2s 自己采一次（xSemaphoreTake 超时当节拍用）；
 * 串口发 '6' 会给 g_dht11_read_sem，它就立刻醒来多采一次。
 * 读一次约 24ms，其中 20ms 起始信号是 vTaskDelay，CPU 照样跑别的任务。
 */
void dht11_task(void *pvParameters)
{
    TickType_t last;
    TickType_t now;
    TickType_t used;

    (void)pvParameters;

    vTaskDelay(pdMS_TO_TICKS(500));       /* 等串口把开机说明打完 */
    DHT11_TaskReport();
    last = xTaskGetTickCount();

    for (;;)
    {
        /* 拿到信号量 = 有人手动要求；超时 = 到 2s 了，自动采一次 */
        (void)xSemaphoreTake(g_dht11_read_sem, pdMS_TO_TICKS(DHT11_PERIOD_MS));

        now  = xTaskGetTickCount();
        used = (TickType_t)(now - last);

        /* 手动触发来得太快（离上次不到 1s）就补足到 1s，别违反传感器时序 */
        if (used < pdMS_TO_TICKS(DHT11_MIN_GAP_MS))
        {
            vTaskDelay(pdMS_TO_TICKS(DHT11_MIN_GAP_MS) - used);
        }

        DHT11_TaskReport();
        last = xTaskGetTickCount();
    }
}
