#include "beep.h"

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

#define SOS_LEN   (sizeof(sos_pattern) / sizeof(sos_pattern[0]))

static uint16_t s_step = 0;   /* 当前段下标 */
static uint16_t s_left = 0;   /* 当前段还剩多少毫秒 */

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

/* 从头开始播：第 0 段是"响"，直接拉响，后半段由 Tick 接管 */
void BEEP_SosStart(void)
{
    s_step = 0;
    s_left = sos_pattern[0];
    g_beep_on = 1;
    BEEP_On();
}

/* 立即停：拉灭并清掉进度，下次从第一声重新开始 */
void BEEP_SosStop(void)
{
    g_beep_on = 0;
    s_step = 0;
    s_left = 0;
    BEEP_Off();
}

/* SysTick 里每 1ms 调一次，走完一段就切到下一段 */
void BEEP_Tick(void)
{
    if (g_beep_on == 0)
    {
        return;
    }

    if (s_left > 0)
    {
        s_left--;
    }

    if (s_left == 0)
    {
        s_step++;
        if (s_step >= SOS_LEN)
        {
            s_step = 0;          /* 一轮播完，从三短重新开始 */
        }

        s_left = sos_pattern[s_step];

        if (s_step & 0x01)
        {
            BEEP_Off();          /* 奇数段：停 */
        }
        else
        {
            BEEP_On();           /* 偶数段：响 */
        }
    }
}
