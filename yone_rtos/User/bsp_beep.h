#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "stm32f10x.h"

/* 蜂鸣器：BEEP = PA8，NPN 三极管驱动，IO 高电平响 */
#define BSP_BEEP_PORT   GPIOA
#define BSP_BEEP_PIN    GPIO_Pin_8

void BSP_BEEP_Init(void);
void BSP_BEEP_On(void);
void BSP_BEEP_Off(void);

#endif /* __BSP_BEEP_H */
