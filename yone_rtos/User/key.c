#include "key.h"
#include "led.h"
#include "beep.h"
#include "FreeRTOS.h"
#include "task.h"

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC, ENABLE);

    /* K1 = PA0，上拉输入 */
    GPIO_InitStruct.GPIO_Pin  = KEY1_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(KEY1_PORT, &GPIO_InitStruct);

    /* K2 = PC13，上拉输入 */
    GPIO_InitStruct.GPIO_Pin  = KEY2_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(KEY2_PORT, &GPIO_InitStruct);
}

/* ===== 任务 3：按键扫描 =====
 * 每 20ms 读一次两个按键：
 *   用 vTaskDelayUntil 而不是 vTaskDelay，扫描周期不会因为别的事情"漂"，
 *   20ms 的采样间隔本身就起到消抖作用（抖动一般在 10ms 以内）。
 * 只在"上一次松开、这一次按下"时才动作，按住不放不会连发。
 */
void KEY_Task(void *pvParameters)
{
    uint8_t k1_last = 1;      /* 1 = 松开（上拉为高） */
    uint8_t k2_last = 1;
    uint8_t k1_now;
    uint8_t k2_now;
    TickType_t last_wake = xTaskGetTickCount();

    (void)pvParameters;

    for (;;)
    {
        k1_now = (uint8_t)GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN);
        k2_now = (uint8_t)GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN);

        /* ---- K1：切换七色灯 ---- */
        if (k1_last == 1 && k1_now == 0)
        {
            g_led_run = (uint8_t)(!g_led_run);

            if (g_led_run)
            {
                /* 打开时立刻显示当前颜色，不用等 LED 任务的下一个 400ms */
                LED_SetColor(LED_ColorTable[g_color_idx][0],
                             LED_ColorTable[g_color_idx][1],
                             LED_ColorTable[g_color_idx][2]);
            }
            else
            {
                LED_Off();
            }
        }

        /* ---- K2：切换蜂鸣器 ---- */
        if (k2_last == 1 && k2_now == 0)
        {
            if (g_beep_on)
            {
                BEEP_SosStop();
            }
            else
            {
                BEEP_SosStart();
            }
        }

        k1_last = k1_now;
        k2_last = k2_now;

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(KEY_SCAN_MS));
    }
}
