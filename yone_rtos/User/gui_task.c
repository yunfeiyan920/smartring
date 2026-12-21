#include "app_config.h"
#include "app_gui.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_usart.h"

/* ===== 任务 6：液晶显示 =====
 *
 * 屏的硬件初始化（FSMC + ILI9341 序列 + 背光）已经在 main 里做完了，
 * 这里只管"什么时候画什么"：
 *
 *   温湿度：dht11_task 采到新数据丢进 g_gui_queue，收到就刷新
 *   开机时间：每 500ms 醒一次，用 xTaskGetTickCount() 换算成 hh:mm:ss
 *   换底色：K1 只改 g_ui_theme，发现变化就整屏重画 + 补一遍数值
 *
 * 画图全部走裸驱（bsp_ili9341_lcd.c），不经过 emWin 库，
 * 所以不会再有 GUI_Init 那一层的不确定性。
 */
void gui_task(void *pvParameters)
{
    APP_Env_t env;
    uint8_t   shown_theme;
    uint32_t  last_sec = 0xFFFFFFFFul;
    uint32_t  sec;
    BaseType_t got;

    (void)pvParameters;

    BSP_LCD_Backlight(1);               /* 保险：背光一定是亮的 */

    env.err     = 1u;                   /* 还没数据，先显示占位 */
    shown_theme = g_ui_theme;

    APP_GUI_Init();
    APP_GUI_UpdateEnv(&env);
    APP_GUI_UpdateUptime(0u);

    for (;;)
    {
        got = xQueueReceive(g_gui_queue, &env, pdMS_TO_TICKS(500));

        if (got == pdPASS)
        {
            APP_GUI_UpdateEnv(&env);
        }

        /* K1 换了底色：整屏重画，再把当前数值补回去 */
        if ((g_ui_theme != shown_theme) && (g_lcd_on != 0u))
        {
            shown_theme = g_ui_theme;
            APP_GUI_SetTheme(shown_theme);
            APP_GUI_UpdateEnv(&env);
        }

        /* 开机时间：1 秒刷新一次 */
        sec = (uint32_t)(xTaskGetTickCount() / 1000u);

        if (sec != last_sec)
        {
            last_sec = sec;
            APP_GUI_UpdateUptime(sec);
            BSP_LCD_Backlight(1);
        }
    }
}
