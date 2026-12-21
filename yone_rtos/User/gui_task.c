#include "app_config.h"
#include "app_gui.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_usart.h"

/* ===== 任务 6：液晶显示 =====
 *
 * 屏的硬件初始化（FSMC + ILI9341 序列 + 背光）已经在 main 里做完了，
 * 这里只管"什么时候画什么"：
 *
 *   温湿度：dht11_task 采到新数据丢进 g_gui_queue，收到就刷新（只数据页）
 *   步  数：step_task 直接改全局 g_step_count，这里发现变了就重画那一个数字
 *   开机时间：每 500ms 醒一次，用 xTaskGetTickCount() 换算成 hh:mm:ss
 *   K1 翻页：g_ui_page 变了就整屏重画目标页
 *   K2 换底色：g_ui_theme 变了就整屏重画（两页共用底色）
 */
void gui_task(void *pvParameters)
{
    APP_Env_t env;
    uint8_t   shown_theme;
    uint8_t   shown_page;
    uint32_t  last_sec = 0xFFFFFFFFul;
    uint32_t  shown_step = 0xFFFFFFFFul;
    uint32_t  sec;
    BaseType_t got;

    (void)pvParameters;

    BSP_LCD_Backlight(1);               /* 保险：背光一定是亮的 */

    env.err      = 1u;                  /* 还没数据，先显示占位 */
    env.temp_int = 0;
    env.temp_dec = 0;
    env.humi_int = 0;
    env.humi_dec = 0;

    shown_theme = g_ui_theme;
    shown_page  = g_ui_page;

    APP_GUI_Init();
    APP_GUI_UpdateEnv(&env);
    APP_GUI_UpdateUptime(0u);
    APP_GUI_UpdateStep(0u);

    for (;;)
    {
        got = xQueueReceive(g_gui_queue, &env, pdMS_TO_TICKS(500));

        if (got == pdPASS)
        {
            APP_GUI_UpdateEnv(&env);
        }

        /* K2 换了底色：整屏重画，再把当前数值补回去 */
        if (g_ui_theme != shown_theme)
        {
            shown_theme = g_ui_theme;
            APP_GUI_SetTheme(shown_theme);
            APP_GUI_UpdateEnv(&env);
            APP_GUI_UpdateStep(g_step_count);
            shown_step = g_step_count;
            APP_GUI_UpdateUptime((uint32_t)(xTaskGetTickCount() / 1000u));
        }

        /* K1 翻了页：整屏重画目标页 */
        if (g_ui_page != shown_page)
        {
            shown_page = g_ui_page;
            APP_GUI_SetPage(shown_page);
            APP_GUI_UpdateEnv(&env);
            APP_GUI_UpdateStep(g_step_count);
            shown_step = g_step_count;
            APP_GUI_UpdateUptime((uint32_t)(xTaskGetTickCount() / 1000u));
        }

        /* 步数：step_task 加了步就重画那个数字（信息页内部直接 return） */
        if (g_step_count != shown_step)
        {
            shown_step = g_step_count;
            APP_GUI_UpdateStep(shown_step);
        }

        /* 开机时间：1 秒刷新一次（信息页内部直接 return） */
        sec = (uint32_t)(xTaskGetTickCount() / 1000u);

        if (sec != last_sec)
        {
            last_sec = sec;
            APP_GUI_UpdateUptime(sec);
            BSP_LCD_Backlight(1);
        }
    }
}
