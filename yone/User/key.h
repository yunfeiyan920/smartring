#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* 按键外部中断：
 * KEY1 = PA0   -> EXTI Line0  ，切换 跑灯 / 灭灯
 * KEY2 = PC13  -> EXTI Line13 ，切换 蜂鸣器 SOS（三短三长三短）播放 / 停止
 * 内部上拉，按下接地，下降沿触发。
 */
void Key_EXTI_Init(void);

#endif /* __KEY_H */
