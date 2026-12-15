#include "stm32f10x.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "systick.h"
#include "usart.h"

/*
 * 野火指南者 STM32F103，SysTick 时基 + 串口（上位机）控制七色灯 / 蜂鸣器
 *
 *   时基：SysTick 1ms 中断（systick.c），替代原来的 TIM2 更新中断
 *         - 数 400ms 切一种灯色（七色循环）
 *         - 每 1ms 推进蜂鸣器 SOS 节奏
 *         - 给串口提供 g_ms_tick，用来判断"一串输入发完没有"
 *
 *   上位机（串口助手 / 串口调试工具，115200 8-N-1）发一个字符：
 *         1 -> 七色灯亮（自动循环）      2 -> 七色灯灭
 *         3 -> 蜂鸣器响（SOS）           4 -> 蜂鸣器停
 *         5 -> 全部关闭（灯灭 + 蜂鸣器停）
 *         ? -> 打印命令表
 *
 *   按键（Task05 保留）：K1(PA0) 切换灯亮/灭，K2(PC13) 切换蜂鸣器开关
 *
 * 灯相关代码在 led.c / led.h，蜂鸣器节奏在 beep.c / beep.h，
 * 按键外部中断在 key.c，1ms 时基与跑灯节拍在 systick.c，
 * 串口初始化、回显与命令解析在 usart.c。
 */
int main(void)
{
    /* 中断优先级分组：2 位抢占 + 2 位子优先级 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    LED_Init();
    BEEP_Init();
    Key_EXTI_Init();

    /* 上电先把灯、蜂鸣器、按键配好，再开 SysTick，
     * 否则第一个 1ms 中断可能跑到还没初始化的外设上
     */
    SysTick_Init();

    /* 串口放在最后初始化：前面都准备好了，再开接收中断 */
    USART1_Init(USART1_BAUD);

    /* 上电打印任务说明，上位机一打开就能看到 */
    USART_SendString("\r\n");
    USART_SendString("==== SysTick timebase + USART1 remote control ====\r\n");
    USART_SendString("Baud 115200 8-N-1.\r\n");
    USART_SendString("1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF\r\n");
    USART_SendString("KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help\r\n");

    while (1)
    {
        /* 灯和蜂鸣器的节拍在 SysTick 中断里跑，按键在 EXTI 里跑；
         * 串口收到的字节由中断存下来，这里取出来回显并执行命令
         */
        USART_Poll();
    }
}
