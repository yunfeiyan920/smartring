#include "app_config.h"
#include "bsp_exti.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_ili9341_lcd.h"

/* 消抖：收到中断事件后先等 20ms，再确认一次电平 */
#define KEY_DEBOUNCE_MS     ( 20 )
/* 连按保护：同一个键 200ms 内的重复事件直接丢掉 */
#define KEY_REPEAT_MS       ( 200 )
/* 长按门槛：按住超过 600ms 算长按 */
#define KEY_LONG_MS         ( 600 )
/* 一直按住最多等 3s 就放行，防止按键卡死把任务堵住 */
#define KEY_MAX_HOLD_MS     ( 3000 )

static uint8_t KEY_IsPressed(uint8_t key_id)
{
    if (key_id == APP_KEY_ID_K1)
    {
        /* 上拉输入，按下为低电平 */
        return (GPIO_ReadInputDataBit(BSP_KEY1_PORT, BSP_KEY1_PIN) == Bit_RESET) ? 1 : 0;
    }

    return (GPIO_ReadInputDataBit(BSP_KEY2_PORT, BSP_KEY2_PIN) == Bit_RESET) ? 1 : 0;
}

/* 按住不放，一直等到松手，返回按住了多少毫秒。
 * 每 10ms 看一眼电平，等待期间 CPU 让给别的任务。
 */
static uint32_t KEY_WaitRelease(uint8_t key_id)
{
    TickType_t start = xTaskGetTickCount();
    TickType_t held;

    while (KEY_IsPressed(key_id) != 0)
    {
        vTaskDelay(pdMS_TO_TICKS(10));

        held = (TickType_t)(xTaskGetTickCount() - start);

        if (held >= pdMS_TO_TICKS(KEY_MAX_HOLD_MS))
        {
            break;
        }
    }

    held = (TickType_t)(xTaskGetTickCount() - start);

    return (uint32_t)held * (uint32_t)portTICK_PERIOD_MS;
}

/* ===== 任务 2：按键（短按 / 长按两套功能并存）=====
 * EXTI 中断只负责往队列里丢一个键号，这边阻塞等；
 * 等到了先睡 20ms（抖动早过去了）再确认电平，确认按下后等松手，
 * 用"按住时长"区分短按和长按：
 *
 *   K1 短按：切换液晶页面（数据页 ⇄ 信息页）
 *   K1 长按：七色灯 开 / 关（和老版本的 K1 完全一样）
 *   K2 短按：换界面底色（黑 / 蓝 / 紫 / 红 循环）
 *   K2 长按：蜂鸣器 SOS 响 / 停（和老版本的 K2 完全一样）
 *
 * 串口命令 1 / 2 / 3 / 4 / 5 那套也照旧，两条路子互不影响。
 */
void key_task(void *pvParameters)
{
    uint8_t    key_id;
    uint32_t   held_ms;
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
        }
        else
        {
            last_k2 = now;
        }

        /* 等松手，量出这一下按了多久 */
        held_ms = KEY_WaitRelease(key_id);

        if (key_id == APP_KEY_ID_K1)
        {
            if (held_ms >= KEY_LONG_MS)
            {
                /* ---- K1 长按：七色灯开 / 关（老功能）---- */
                if (g_led_run == 0)
                {
                    g_led_run = 1;
                    BSP_LED_SetIndex(g_color_idx);  /* 先把当前颜色点亮，下一拍再换色 */
                }
                else
                {
                    g_led_run = 0;
                    BSP_LED_Off();
                }
            }
            else
            {
                /* ---- K1 短按：切换页面（数据页 ⇄ 信息页）----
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
        }
        else
        {
            if (held_ms >= KEY_LONG_MS)
            {
                /* ---- K2 长按：蜂鸣器 SOS 响 / 停（老功能）---- */
                if (g_beep_on == 0)
                {
                    g_beep_on = 1;              /* beep_task 下一拍开始播 SOS */
                }
                else
                {
                    g_beep_on = 0;
                    BSP_BEEP_Off();             /* 先拉灭，不等任务调度 */
                }
            }
            else
            {
                /* ---- K2 短按：换界面底色（0 黑 → 1 蓝 → 2 紫 → 3 红 循环）---- */
                g_ui_theme = (uint8_t)((g_ui_theme + 1u) % 4u);

                if (g_lcd_on == 0)
                {
                    g_lcd_on = 1;
                    BSP_LCD_Backlight(1);
                }
            }
        }
    }
}
