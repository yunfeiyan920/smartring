#include "stm32f10x.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "tim.h"

/*
 * 野火指南者 STM32F103，中断控制七色灯 + 蜂鸣器 SOS
 *   K1(PA0)  ：按一下 RGB 灯开始七色循环，再按一下灯灭
 *   K2(PC13) ：按一下蜂鸣器循环播 SOS（三短 三长 三短），再按一下停止
 *
 * 灯相关代码在 led.c / led.h，蜂鸣器节奏在 beep.c / beep.h，
 * 按键外部中断在 key.c，1ms 时基 + 跑灯节拍在 tim.c。
 */
int main(void)
{
    /* 中断优先级分组：2 位抢占 + 2 位子优先级 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    LED_Init();
    BEEP_Init();
    Key_EXTI_Init();
    TIM2_Step_Init();

    while (1)
    {
        /* 主循环空转，任务全部在中断里完成 */
    }
}
