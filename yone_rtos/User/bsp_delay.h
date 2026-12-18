#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

/* 延时驱动
 *   BSP_DelayMs()  -> 用 vTaskDelay，睡多久都不占 CPU（只能在任务里用）
 *   BSP_DelayUs()  -> 微秒级忙等，靠 TIM2 做 1MHz 跑表（DHT11 时序用）
 * 两个都要先调 BSP_Delay_Init() 初始化 TIM2
 */
void     BSP_Delay_Init(void);

/* 当前微秒计数（16 位，自己跑，差值用 (uint16_t) 相减会自动处理回绕） */
uint16_t BSP_Delay_GetUs(void);

void     BSP_DelayUs(uint16_t us);
void     BSP_DelayMs(uint32_t ms);

#endif /* __BSP_DELAY_H */
