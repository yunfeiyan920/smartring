#include "systick.h"
#include "led.h"
#include "beep.h"

/* 跑灯换色周期：400ms，也就是 400 个 SysTick 节拍 */
#define LED_STEP_MS   400

volatile uint32_t g_ms_tick = 0;         /* 全局毫秒计数 */
static   uint16_t s_led_cnt  = 0;        /* 跑灯换色用的分频计数 */

/* 计算 Systick 重装值 = SystemCoreClock / 1000 - 1
 * SystemCoreClock 由 system_stm32f10x.c 维护，主频 72MHz 时就是 72000000，
 * 所以重装值 71999，一个周期正好 1ms
 */
void SysTick_Init(void)
{
    /* 清空计数、关掉中断和计数器，防止重配过程中进一次误中断 */
    SysTick->CTRL = 0;
    SysTick->LOAD = (SystemCoreClock / SYSTICK_1MS_TICKS) - 1U;
    SysTick->VAL  = 0;

    /* 时钟源 = HCLK/1（AHB 不分频，72MHz），计数到 0 产生中断 */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk   |
                    SysTick_CTRL_ENABLE_Msk;

    /* 优先级给到最低（分组 2 下 4 位优先级，15 = 抢占 3、子优先级 3）：
     * 1ms 时基是"背景心跳"，不允许打断串口接收、按键、跑灯这些实时响应
     */
    NVIC_SetPriority(SysTick_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);
}

/* SysTick 中断：1ms 一次，只做计数和打节拍，绝不在这里死等 */
void SysTick_Handler(void)
{
    g_ms_tick++;

    /* 蜂鸣器：常鸣时什么都做，SOS 时按节奏表翻转 IO */
    BEEP_Tick();

    /* 七色灯：累计 400ms 才切一次颜色，相当于硬件分频 */
    s_led_cnt++;
    if (s_led_cnt >= LED_STEP_MS)
    {
        s_led_cnt = 0;
        LED_StepTick();
    }
}

/* 阻塞延时：只在主循环里用。
 * 注意不能在中断里调用——SysTick 优先级最低，进了中断它就没法再进，
 * g_ms_tick 不再增加，这里会死循环。
 */
void SysTick_DelayMs(uint32_t ms)
{
    uint32_t start = g_ms_tick;

    while ((uint32_t)(g_ms_tick - start) < ms)
    {
    }
}
