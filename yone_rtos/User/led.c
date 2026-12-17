#include "led.h"
#include "FreeRTOS.h"
#include "task.h"

/* 七色：红、绿、蓝、黄(R+G)、紫(R+B)、青(G+B)、白(R+G+B)，0=亮 1=灭 */
const uint8_t LED_ColorTable[LED_COLOR_NUM][3] = {
    {0, 1, 1},  /* 红 */
    {1, 0, 1},  /* 绿 */
    {1, 1, 0},  /* 蓝 */
    {0, 0, 1},  /* 黄 */
    {0, 1, 0},  /* 紫 */
    {1, 0, 0},  /* 青 */
    {0, 0, 0},  /* 白 */
};

volatile uint8_t g_led_run   = 0;   /* 上电默认灯灭 */
volatile uint8_t g_color_idx = 0;

void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStruct.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_PORT, &GPIO_InitStruct);

    LED_Off();
}

void LED_Off(void)
{
    /* 共阳极：全拉高，三色熄灭 */
    GPIO_SetBits(LED_PORT, LED_R_PIN | LED_G_PIN | LED_B_PIN);
}

void LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    /* r/g/b 为 0 时拉低点亮，为 1 时拉高熄灭 */
    if (r == 0) GPIO_ResetBits(LED_PORT, LED_R_PIN);
    else        GPIO_SetBits(LED_PORT, LED_R_PIN);

    if (g == 0) GPIO_ResetBits(LED_PORT, LED_G_PIN);
    else        GPIO_SetBits(LED_PORT, LED_G_PIN);

    if (b == 0) GPIO_ResetBits(LED_PORT, LED_B_PIN);
    else        GPIO_SetBits(LED_PORT, LED_B_PIN);
}

/* ===== 任务 1：七色循环 =====
 * 这就是 RTOS 版的"节拍"：以前靠 SysTick 里数 400 个 1ms，
 * 现在直接 vTaskDelay(400)，延时期间 CPU 让给别的任务，一点不浪费。
 * 灯灭时也不能死等（会把 CPU 占满），所以还是延时 100ms 再查一次标志。
 */
void LED_Task(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        if (g_led_run == 0)
        {
            vTaskDelay(pdMS_TO_TICKS(100));   /* 灯灭：睡 100ms 再问一次 */
            continue;
        }

        g_color_idx = (uint8_t)((g_color_idx + 1) % LED_COLOR_NUM);
        LED_SetColor(LED_ColorTable[g_color_idx][0],
                     LED_ColorTable[g_color_idx][1],
                     LED_ColorTable[g_color_idx][2]);

        vTaskDelay(pdMS_TO_TICKS(LED_STEP_MS));
    }
}
