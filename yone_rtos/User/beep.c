#include "beep.h"
#include "FreeRTOS.h"
#include "task.h"

volatile uint8_t g_beep_on = 0;   /* 上电默认静音 */

#define DOT_MS    (1  * SOS_UNIT_MS)    /* 短音 */
#define DASH_MS   (3  * SOS_UNIT_MS)    /* 长音 */
#define GAP_MS    (1  * SOS_UNIT_MS)    /* 音间隔 */
#define LGAP_MS   (3  * SOS_UNIT_MS)    /* 字母间隔 */
#define REST_MS   (10 * SOS_UNIT_MS)    /* 整组播完后的停顿 */

/* 节奏表：每两个数是一段，[0]=响多少毫秒，[1]=停多少毫秒
 * 下标偶数=响，奇数=停
 */
static const uint16_t sos_pattern[] =
{
    DOT_MS,  GAP_MS,   DOT_MS,  GAP_MS,   DOT_MS,  LGAP_MS,   /* S  ·  ·  ·  */
    DASH_MS, GAP_MS,   DASH_MS, GAP_MS,   DASH_MS, LGAP_MS,   /* O  —  —  —  */
    DOT_MS,  GAP_MS,   DOT_MS,  GAP_MS,   DOT_MS,  REST_MS    /* S  ·  ·  ·  */
};

#define SOS_LEN   ( sizeof( sos_pattern ) / sizeof( sos_pattern[0] ) )

/* 分段延时：一段最长 2000ms，如果直接 vTaskDelay 一次，
 * 用户发 4 号命令要等这一整段响完才停。所以拆成 20ms 一小步，
 * 每一小步都检查一次 g_beep_on，做到 20ms 内就能停下来。
 */
#define BEEP_CHUNK_MS   20

static void BEEP_DelayChunk(uint16_t ms)
{
    while (ms > 0 && g_beep_on)
    {
        uint16_t step = (ms > BEEP_CHUNK_MS) ? BEEP_CHUNK_MS : ms;

        vTaskDelay(pdMS_TO_TICKS(step));
        ms = (uint16_t)(ms - step);
    }
}

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStruct.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStruct);

    BEEP_Off();
}

void BEEP_On(void)
{
    GPIO_SetBits(BEEP_PORT, BEEP_PIN);
}

void BEEP_Off(void)
{
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
}

/* 打开：只置标志，真正的节奏由 BEEP_Task 播 */
void BEEP_SosStart(void)
{
    g_beep_on = 1;
}

/* 立即停：清标志并马上拉灭，不用等任务调度 */
void BEEP_SosStop(void)
{
    g_beep_on = 0;
    BEEP_Off();
}

/* ===== 任务 2：SOS 节奏 =====
 * 静音时 50ms 查一次标志；播放时按节奏表一段一段延时。
 * 以前是 SysTick 里每 1ms 递减 s_left，现在改成任务自己延时，
 * 中断里一点逻辑都没有了。
 */
void BEEP_Task(void *pvParameters)
{
    uint8_t i;

    (void)pvParameters;

    for (;;)
    {
        if (g_beep_on == 0)
        {
            BEEP_Off();
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        /* 播一轮 SOS：偶数段响、奇数段停 */
        for (i = 0; i < SOS_LEN && g_beep_on; i++)
        {
            if ((i & 0x01) == 0)
            {
                BEEP_On();
            }
            else
            {
                BEEP_Off();
            }

            BEEP_DelayChunk(sos_pattern[i]);
        }
    }
}
