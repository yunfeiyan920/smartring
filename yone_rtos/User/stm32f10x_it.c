#include "stm32f10x.h"
#include "stm32f10x_it.h"
#include "bsp_led.h"

/* Cortex-M3 内核异常处理
 *
 * 注意：SVC_Handler / PendSV_Handler / SysTick_Handler 三个函数
 * 已经被 FreeRTOS 的 port.c 接管（在 FreeRTOSConfig.h 里用
 * vPortSVCHandler / xPortPendSVHandler / xPortSysTickHandler 改名过去），
 * 本文件千万不能再写它们，否则链接报 multiply defined symbol。
 *
 * 同理，USART1 接收中断写在 usart.c，不要在本文件重复定义。
 *
 * ★ 调试用：任何内核异常都让 RGB 灯【白光快闪】再死循环，
 *   这样不用串口也能知道"程序跑飞了"，而不是"卡在某个死等里"。
 */

static void Fault_Signal(void)
{
    BSP_LED_FaultSignal();   /* 白灯快闪 = HardFault / 内核异常（不返回） */
}

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    Fault_Signal();
}

void MemManage_Handler(void)
{
    Fault_Signal();
}

void BusFault_Handler(void)
{
    Fault_Signal();
}

void UsageFault_Handler(void)
{
    Fault_Signal();
}

void DebugMon_Handler(void)
{
}
