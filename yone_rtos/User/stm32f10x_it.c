#include "stm32f10x.h"
#include "stm32f10x_it.h"

/* Cortex-M3 内核异常处理
 *
 * 注意：SVC_Handler / PendSV_Handler / SysTick_Handler 三个函数
 * 已经被 FreeRTOS 的 port.c 接管（在 FreeRTOSConfig.h 里用
 * vPortSVCHandler / xPortPendSVHandler / xPortSysTickHandler 改名过去），
 * 本文件千万不能再写它们，否则链接报 multiply defined symbol。
 *
 * 同理，USART1 接收中断写在 usart.c，不要在本文件重复定义。
 */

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

void DebugMon_Handler(void)
{
}
