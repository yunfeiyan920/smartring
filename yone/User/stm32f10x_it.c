#include "stm32f10x.h"
#include "stm32f10x_it.h"

/* Cortex-M3 内核异常处理（保持模板默认空实现） */

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    while (1)
    {
    }
}

void MemManage_Handler(void)
{
    while (1)
    {
    }
}

void BusFault_Handler(void)
{
    while (1)
    {
    }
}

void UsageFault_Handler(void)
{
    while (1)
    {
    }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

/* 本工程使用 TIM2 做跑灯节拍，未使用 SysTick，这里保留空实现 */
void SysTick_Handler(void)
{
}

/* 外部中断 EXTI0 / EXTI15_10 和定时器 TIM2 的中断服务函数
 * 分别写在 key.c 和 tim.c 中，不要在本文件重复定义，
 * 否则链接会报 multiply defined symbol。
 */
