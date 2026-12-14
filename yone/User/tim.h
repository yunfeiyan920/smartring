#ifndef __TIM_H
#define __TIM_H

#include "stm32f10x.h"

/* TIM2 更新中断做统一时基：
 *   1ms 一步，给蜂鸣器 SOS 节奏计数；
 *   累计 400ms 给跑灯切一种颜色。
 */
void TIM2_Step_Init(void);

#endif /* __TIM_H */
