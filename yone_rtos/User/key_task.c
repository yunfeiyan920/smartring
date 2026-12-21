#include "app_config.h"
#include "bsp_exti.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_ili9341_lcd.h"

/* 消抖：收到中断事件后先等 20ms，再确认一次电平 */
#define KEY_DEBOUNCE_MS     ( 20 )
/* 连按保护：同一个键 200ms 内的重复事件直接丢掉 */
#define KEY_REPEAT_MS       ( 200 )

static uint8_t KEY_IsPressed(uint8_t key_id)
{
    if (key_id == APP_KEY_ID_K1)
    {
        /* 上拉输入，按下为低电平 */
        return (GPIO_ReadInputDataBit(BSP_KEY1_PORT, BSP_KEY1_PIN) == Bit_RESET) ? 1 : 0;
    }

    return (GPIO_ReadInputDataBit(BSP_KEY2_PORT, BSP_KEY2_PIN) == Bit_RESET) ? 1 : 0;
}

/* ===== 任务 2：按键 =====
 * EXTI 中断只负责往队列里丢一个键号，这边阻塞等；
 * 等到了先睡 20ms（抖动早过去了）再确认电平，确认按下才动业务。
 *   K1：切换液晶页面（数据页 ⇄ 信息页）
 *   K2：换界面底色（黑 / 蓝 / 紫 / 红 循环）
 * 七色灯和蜂鸣器仍用串口命令 1 / 2 / 3 / 4 / 5 控制。
 */
void key_task(void *pvParameters)
{
    uint8_t    key_id;
    TickType_t last_k1 = 0;
    TickType_t last_k2 = 0;
    TickType_t now;
    TickType_t last;

    (void)pvParameters;

    for (;;)
    {
        if (xQueueReceive(g_key_event_queue, &key_id, portMAX_DELAY) != pdPASS)
        {
            continue;
        }

        vTaskDelay(pdMS_TO_TICKS(KEY_DEBOUNCE_MS));

        if (KEY_IsPressed(key_id) == 0)
        {
            continue;                       /* 只是抖了一下，没真按 */
        }

        now  = xTaskGetTickCount();
        last = (key_id == APP_KEY_ID_K1) ? last_k1 : last_k2;

        if ((TickType_t)(now - last) < pdMS_TO_TICKS(KEY_REPEAT_MS))
        {
            continue;                       /* 按太快，当重复事件丢掉 */
        }

        if (key_id == APP_KEY_ID_K1)
        {
            last_k1 = now;

            /* K1：切换页面（0 数据页 ⇄ 1 信息页）。
             * 只改全局标志，真正的重画交给 gui_task，避免两个任务同时
             * 往显存里写（FSMC 上没有互斥，会画出花屏）。
             */
            g_ui_page = (uint8_t)((g_ui_page + 1u) % 2u);

            if (g_lcd_on == 0)
            {
                g_lcd_on = 1;
                BSP_LCD_Backlight(1);       /* 顺手保证背光是亮的，看得见变化 */
            }
        }
        else
        {
            last_k2 = now;

            /* K2：换界面底色（0 黑 → 1 蓝 → 2 紫 → 3 红 循环） */
            g_ui_theme = (uint8_t)((g_ui_theme + 1u) % 4u);

            if (g_lcd_on == 0)
            {
                g_lcd_on = 1;
                BSP_LCD_Backlight(1);
            }
        }
    }
}
