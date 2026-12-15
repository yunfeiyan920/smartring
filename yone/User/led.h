#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* 野火指南者 RGB 全彩灯（共阳极，IO 输出低电平点亮）
 * LED_R = PB5   LED_G = PB0   LED_B = PB1
 */
#define LED_PORT        GPIOB
#define LED_R_PIN       GPIO_Pin_5
#define LED_G_PIN       GPIO_Pin_0
#define LED_B_PIN       GPIO_Pin_1

#define LED_COLOR_NUM   7

/* 七色颜色表：R G B，0=亮 1=灭 */
extern const uint8_t LED_ColorTable[LED_COLOR_NUM][3];

/* 全局状态标志 */
extern volatile uint8_t g_led_run;    /* 1=跑灯中  0=灯灭 */
extern volatile uint8_t g_color_idx;  /* 当前颜色下标 0~6 */

void LED_Init(void);
void LED_Off(void);
void LED_SetColor(uint8_t r, uint8_t g, uint8_t b);
void LED_StepTick(void);              /* SysTick 节拍调用：跑灯状态下切下一色 */

#endif /* __LED_H */
