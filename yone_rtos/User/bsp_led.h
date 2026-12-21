#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h"

/* 野火指南者 RGB 全彩灯（共阳极，IO 输出低电平点亮）
 * LED_R = PB5   LED_G = PB0   LED_B = PB1
 */
#define BSP_LED_PORT      GPIOB
#define BSP_LED_R_PIN     GPIO_Pin_5
#define BSP_LED_G_PIN     GPIO_Pin_0
#define BSP_LED_B_PIN     GPIO_Pin_1

#define BSP_LED_COLOR_NUM 7

void BSP_LED_Init(void);
void BSP_LED_Off(void);
void BSP_LED_SetColor(uint8_t r, uint8_t g, uint8_t b);

/* 按七色表下标点亮：0 红 1 绿 2 蓝 3 黄 4 紫 5 青 6 白 */
void BSP_LED_SetIndex(uint8_t idx);

/* 致命错误信号：白光快速闪烁（不返回）
 * 内核异常、任务栈溢出、堆内存不足、configASSERT 失败、任务创建失败都会进这里
 */
void BSP_LED_FaultSignal(void);

#endif /* __BSP_LED_H */
