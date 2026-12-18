#include "bsp_dht11.h"
#include "bsp_delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* ---- 引脚方向切换：主机发信号时是推挽输出，读数据时是上拉输入 ---- */
static void BSP_DHT11_PinOutput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.GPIO_Pin   = BSP_DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_DHT11_PORT, &GPIO_InitStruct);
}

static void BSP_DHT11_PinInput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    GPIO_InitStruct.GPIO_Pin   = BSP_DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;   /* 板上另有 4.7k 上拉，双保险 */
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_DHT11_PORT, &GPIO_InitStruct);
}

static uint8_t BSP_DHT11_Level(void)
{
    return (uint8_t)GPIO_ReadInputDataBit(BSP_DHT11_PORT, BSP_DHT11_PIN);
}

/* 等总线变成 level（0/1），超过 timeout_us 就返回 0 */
static uint8_t BSP_DHT11_WaitLevel(uint8_t level, uint16_t timeout_us)
{
    uint16_t start = BSP_Delay_GetUs();

    while (BSP_DHT11_Level() != level)
    {
        if ((uint16_t)(BSP_Delay_GetUs() - start) > timeout_us)
        {
            return 0;
        }
    }

    return 1;
}

/* 读一个 bit：每 bit 都是"50us 低 + 高电平"，
 * 高电平 26~28us 表示 0，70us 表示 1，45us 当分界
 */
static uint8_t BSP_DHT11_ReadBit(uint8_t *bit)
{
    uint16_t start;
    uint16_t width;

    if (!BSP_DHT11_WaitLevel(1, 100))     /* 等 50us 低电平结束 */
    {
        return 0;
    }

    start = BSP_Delay_GetUs();            /* 高电平开始计时 */

    if (!BSP_DHT11_WaitLevel(0, 150))     /* 等高电平结束 */
    {
        return 0;
    }

    width = (uint16_t)(BSP_Delay_GetUs() - start);
    *bit  = (width > 45) ? 1 : 0;

    return 1;
}

/* 应答 + 40bit + 校验；这一段要求没有任务切换，
 * 由 BSP_DHT11_Read 用 vTaskSuspendAll 保护
 */
static uint8_t BSP_DHT11_ReadFrames(uint8_t *humi_int, uint8_t *humi_dec,
                                    int8_t *temp_int, int8_t *temp_dec)
{
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    uint8_t i;
    uint8_t j;
    uint8_t bit;
    uint8_t byte;

    /* 从机应答：拉低 80us，再拉高 80us */
    if (!BSP_DHT11_WaitLevel(0, 100))
    {
        return BSP_DHT11_ERR_NO_RESP;
    }

    if (!BSP_DHT11_WaitLevel(1, 100))
    {
        return BSP_DHT11_ERR_TIMEOUT;
    }

    if (!BSP_DHT11_WaitLevel(0, 100))
    {
        return BSP_DHT11_ERR_TIMEOUT;
    }

    /* 连续 40bit，5 个字节，高位先出 */
    for (i = 0; i < 5; i++)
    {
        byte = 0;

        for (j = 0; j < 8; j++)
        {
            if (!BSP_DHT11_ReadBit(&bit))
            {
                return BSP_DHT11_ERR_TIMEOUT;
            }

            byte = (uint8_t)((byte << 1) | bit);
        }

        buf[i] = byte;
    }

    /* 校验：前 4 字节之和的低 8 位 == 第 5 字节 */
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return BSP_DHT11_ERR_CHECK;
    }

    *humi_int = buf[0];
    *humi_dec = buf[1];
    *temp_int = (int8_t)buf[2];
    *temp_dec = (int8_t)buf[3];

    return BSP_DHT11_OK;
}

uint8_t BSP_DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                       int8_t *temp_int, int8_t *temp_dec)
{
    uint8_t err;

    /* 1) 起始信号：主机拉低总线 >= 18ms。
     *    这里用 vTaskDelay，20ms 里 CPU 去跑别的任务，总线照样保持低电平
     */
    BSP_DHT11_PinOutput();
    GPIO_ResetBits(BSP_DHT11_PORT, BSP_DHT11_PIN);
    vTaskDelay(pdMS_TO_TICKS(20));

    /* 2) 释放总线：先输出高，再切成输入，靠上拉把线拉高 */
    GPIO_SetBits(BSP_DHT11_PORT, BSP_DHT11_PIN);
    BSP_DHT11_PinInput();

    /* 3) 应答 + 40bit 一共约 4ms，时序很紧，
     *    挂起调度器防止别的任务插进来把 26us / 70us 拖歪。
     *    挂起不影响中断，串口字节照样进队列。
     */
    vTaskSuspendAll();
    err = BSP_DHT11_ReadFrames(humi_int, humi_dec, temp_int, temp_dec);
    (void)xTaskResumeAll();

    return err;
}

void BSP_DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(BSP_DHT11_GPIO_CLK, ENABLE);

    /* 平时是上拉输入，总线空闲为高 */
    GPIO_InitStruct.GPIO_Pin   = BSP_DHT11_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_DHT11_PORT, &GPIO_InitStruct);
}
