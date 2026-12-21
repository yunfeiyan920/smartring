#include "app_config.h"
#include "bsp_led.h"

/* 每种颜色停留多久（毫秒）：这个就是以前 SysTick 里数的 400 */
#define LED_STEP_MS     ( 400 )

/* ===== 任务 1：七色循环 =====
 * RTOS 版的"节拍"：以前靠 SysTick 每 1ms 递减一个计数，
 * 现在直接 vTaskDelay(400)，睡觉期间 CPU 让给别的任务。
 * 灯灭时也不能死等（会把 CPU 占满），所以延 100ms 再查一次标志。
 */
void led_task(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        if (g_led_run == 0)
        {
            /* 诊断期蓝灯被 vApplicationTickHook 拿去当"节拍心跳"了，
             * 这里就不要再动灯，免得和心跳抢 PB1。
             */
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        g_color_idx = (uint8_t)((g_color_idx + 1) % BSP_LED_COLOR_NUM);
        BSP_LED_SetIndex(g_color_idx);

        vTaskDelay(pdMS_TO_TICKS(LED_STEP_MS));
    }
}
