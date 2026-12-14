#include "tim.h"
#include "led.h"
#include "beep.h"

/* 跑灯换色周期：400ms */
#define LED_STEP_MS   400

static volatile uint16_t s_led_cnt = 0;

/* TIM2 挂在 APB1，定时器时钟为 72MHz */
void TIM2_Step_Init(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStruct;
    NVIC_InitTypeDef        NVIC_InitStruct;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* 72MHz / 72 = 1MHz，一个计数 1us */
    TIM_TimeBaseStruct.TIM_Prescaler     = 72 - 1;
    /* 1MHz 下计 1000 个数 = 1ms 一次更新中断 */
    TIM_TimeBaseStruct.TIM_Period        = 1000 - 1;
    TIM_TimeBaseStruct.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseStruct.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStruct);

    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);

    NVIC_InitStruct.NVIC_IRQChannel                   = TIM2_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority  = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority         = 0;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    TIM_Cmd(TIM2, ENABLE);
}

/* 全局 1ms 计数：串口判断"一串输入什么时候结束"时拿来算空闲时间 */
volatile uint32_t g_ms_tick = 0;

/* TIM2 更新中断：1ms 一次
 *   1) 全局毫秒计数
 *   2) 推进蜂鸣器 SOS 节奏（短音/长音/间隔全靠它）
 *   3) 数到 400ms 切一种灯色
 */
void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
    {
        g_ms_tick++;

        BEEP_Tick();

        s_led_cnt++;
        if (s_led_cnt >= LED_STEP_MS)
        {
            s_led_cnt = 0;
            LED_StepTick();
        }

        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    }
}
