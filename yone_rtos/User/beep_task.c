#include "app_config.h"
#include "bsp_beep.h"

/* SOS 节奏：以 100ms 为一个单位（摩尔斯码的点长） */
#define SOS_UNIT_MS     ( 100 )

#define DOT_MS          ( 1  * SOS_UNIT_MS )   /* 短音 */
#define DASH_MS         ( 3  * SOS_UNIT_MS )   /* 长音 */
#define GAP_MS          ( 1  * SOS_UNIT_MS )   /* 音间隔 */
#define LGAP_MS         ( 3  * SOS_UNIT_MS )   /* 字母间隔 */
#define REST_MS         ( 10 * SOS_UNIT_MS )   /* 整组播完后的停顿 */

/* 节奏表：偶数下标=响多少毫秒，奇数下标=停多少毫秒 */
static const uint16_t s_sos_pattern[] =
{
    DOT_MS,  GAP_MS,   DOT_MS,  GAP_MS,   DOT_MS,  LGAP_MS,   /* S  ·  ·  ·  */
    DASH_MS, GAP_MS,   DASH_MS, GAP_MS,   DASH_MS, LGAP_MS,   /* O  —  —  —  */
    DOT_MS,  GAP_MS,   DOT_MS,  GAP_MS,   DOT_MS,  REST_MS    /* S  ·  ·  ·  */
};

#define SOS_LEN   ( sizeof( s_sos_pattern ) / sizeof( s_sos_pattern[0] ) )

/* 分段延时：一段最长 1000ms，如果一次 vTaskDelay 到底，
 * 用户发 4 号命令就得等这整段响完。拆成 20ms 一小步，
 * 每一小步都看一眼 g_beep_on，做到 20ms 内停下来。
 */
#define BEEP_CHUNK_MS   ( 20 )

static void BEEP_DelayChunk(uint16_t ms)
{
    while (ms > 0 && g_beep_on)
    {
        uint16_t step = (ms > BEEP_CHUNK_MS) ? BEEP_CHUNK_MS : ms;

        vTaskDelay(pdMS_TO_TICKS(step));
        ms = (uint16_t)(ms - step);
    }
}

/* ===== 任务 3：蜂鸣器 SOS 节奏 =====
 * 静音时 50ms 查一次标志；播放时按节奏表一段一段延时。
 * 中断里一点逻辑都没有，蜂鸣器完全由这个任务"演"出来。
 */
void beep_task(void *pvParameters)
{
    uint8_t i;

    (void)pvParameters;

    for (;;)
    {
        if (g_beep_on == 0)
        {
            BSP_BEEP_Off();
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        /* 播一轮 SOS：偶数段响、奇数段停 */
        for (i = 0; i < SOS_LEN && g_beep_on; i++)
        {
            if ((i & 0x01) == 0)
            {
                BSP_BEEP_On();
            }
            else
            {
                BSP_BEEP_Off();
            }

            BEEP_DelayChunk(s_sos_pattern[i]);
        }
    }
}
