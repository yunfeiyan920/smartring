#include "stm32f10x.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "tim.h"
#include "usart.h"

/*
 * 野火指南者 STM32F103，中断控制七色灯 + 蜂鸣器 SOS
 *   Task05（保留）：K1(PA0) 切换七色循环 / 灭灯；K2(PC13) 切换蜂鸣器 SOS
 *   Task06（新增）：USART1 接收中断，串口发字符也能控制灯和蜂鸣器
 *                   1~7 固定颜色，0 灭灯，A 自动循环开关，B 蜂鸣器 SOS 开关
 *
 * 灯相关代码在 led.c / led.h，蜂鸣器节奏在 beep.c / beep.h，
 * 按键外部中断在 key.c，1ms 时基 + 跑灯节拍在 tim.c，
 * 串口初始化、回显与命令解析在 usart.c。
 */
int main(void)
{
    /* 中断优先级分组：2 位抢占 + 2 位子优先级 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    LED_Init();
    BEEP_Init();
    Key_EXTI_Init();
    TIM2_Step_Init();

    /* 串口放在最后初始化：前面灯和蜂鸣器都准备好，再开接收中断 */
    USART1_Init(USART1_BAUD);

    /* 上电打印任务说明，和野火调试助手的现象对应 */
    USART_SendString("\r\n");
    USART_SendString("==== Task06 USART1 RXNE interrupt echo ====\r\n");
    USART_SendString("Baud 115200 8-N-1. Type a char, MCU echoes it back.\r\n");
    USART_SendString("KEY1 toggles LED, KEY2 toggles BEEP (task5 kept).\r\n");
    USART_SendString("Commands: 1-7 color, 0 off, A auto, B buzzer, ? help\r\n");

    while (1)
    {
        /* 灯和蜂鸣器的节拍在定时器/外部中断里跑；
         * 串口收到的字节由中断存进缓冲，这里取出来回显并执行命令
         */
        USART_Poll();
    }
}
