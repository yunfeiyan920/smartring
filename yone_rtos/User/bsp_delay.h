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

/* 【诊断用】把 TIM2 的更新中断打开，用它当"独立心跳"：
 * 完全不经过 FreeRTOS —— 绿灯每 0.5 秒翻一次。
 *   绿灯闪 = CPU 在跑、中断系统没被关掉（FreeRTOS 之外的东西都正常）
 *   绿灯不闪 = 全局中断被关了（某个临界区/挂起调度卡死）
 * 诊断完把这句删掉就行，不影响正规功能。
 */
void     BSP_Delay_TimIrqHeartbeatInit(void);

#endif /* __BSP_DELAY_H */
