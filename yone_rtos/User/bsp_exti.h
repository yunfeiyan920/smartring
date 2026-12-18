#ifndef __BSP_EXTI_H
#define __BSP_EXTI_H

#include "stm32f10x.h"

/* 两个按键（上拉输入，按下接地，所以用下降沿触发）
 *   KEY1 = PA0  -> EXTI0
 *   KEY2 = PC13 -> EXTI13（在 EXTI15_10 里）
 */
#define BSP_KEY1_PORT   GPIOA
#define BSP_KEY1_PIN    GPIO_Pin_0
#define BSP_KEY1_EXTI   EXTI_Line0
#define BSP_KEY1_PORT_SRC GPIO_PortSourceGPIOA
#define BSP_KEY1_PIN_SRC  GPIO_PinSource0
#define BSP_KEY1_IRQn   EXTI0_IRQn

#define BSP_KEY2_PORT   GPIOC
#define BSP_KEY2_PIN    GPIO_Pin_13
#define BSP_KEY2_EXTI   EXTI_Line13
#define BSP_KEY2_PORT_SRC GPIO_PortSourceGPIOC
#define BSP_KEY2_PIN_SRC  GPIO_PinSource13
#define BSP_KEY2_IRQn   EXTI15_10_IRQn

/* 开两个按键的外部中断；中断里只做"把键号丢进队列"，不做业务 */
void BSP_EXTI_Init(void);

#endif /* __BSP_EXTI_H */
