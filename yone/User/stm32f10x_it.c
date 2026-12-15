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

/* 注意：SysTick_Handler 写在 systick.c 里（本工程用 SysTick 做 1ms 时基），
 * 这里千万不能再写一个空的 SysTick_Handler，否则链接报
 * "multiply defined symbol SysTick_Handler"。
 *
 * 同理，外部中断 EXTI0 / EXTI15_10 写在 key.c，
 * USART1 接收中断写在 usart.c，都不要在本文件重复定义。
 */
