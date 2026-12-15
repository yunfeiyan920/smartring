#ifndef __SYSTICK_H
#define __SYSTICK_H

#include "stm32f10x.h"

/* ===== SysTick 系统时基（Cortex-M3 内核自带的 24 位递减计数器）=====
 * 时钟源 = 内核时钟 72MHz / 1000 = 72000 个计数，1ms 溢出一次
 * 用它替代原来的 TIM2 更新中断，做整个工程唯一的时基：
 *   1) g_ms_tick 全局毫秒计数（串口判断"一串输入结束没有"）
 *   2) 蜂鸣器节奏推进（BEEP_Tick）
 *   3) 七色灯换色（每 LED_STEP_MS 毫秒切一色）
 *
 * 这么做的好处：不占用任何外设定时器，TIM2 空出来可以留给 PWM 调光、
 * 输入捕获等后续功能；SysTick 重装值是硬件精确计算的，时基不会有
 * 预分频误差累积，跑灯周期和 SOS 节奏都是"准"的。
 */
#define SYSTICK_1MS_TICKS   1000U        /* 1ms 的重装计数值（72MHz/1000） */

extern volatile uint32_t g_ms_tick;      /* 上电后每 1ms 加 1 */

void SysTick_Init(void);                 /* 配 1ms 中断，必须在 main 里调用一次 */
void SysTick_DelayMs(uint32_t ms);       /* 基于 g_ms_tick 的阻塞延时，只能主循环用 */

#endif /* __SYSTICK_H */
