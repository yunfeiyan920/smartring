#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* 按键（RTOS 版改成"定时扫描"，不再用外部中断）：
 *   K1 = PA0  -> 切换 七色灯 亮 / 灭
 *   K2 = PC13 -> 切换 蜂鸣器 SOS 响 / 停
 * 上拉输入，按下为低电平。KEY_Task 每 20ms 扫一次，
 * 既做软件消抖，也不占中断资源。
 */
#define KEY1_PORT   GPIOA
#define KEY1_PIN    GPIO_Pin_0
#define KEY2_PORT   GPIOC
#define KEY2_PIN    GPIO_Pin_13

#define KEY_SCAN_MS 20

void KEY_Init(void);
void KEY_Task(void *pvParameters);    /* FreeRTOS 任务 3：按键扫描 */

#endif /* __KEY_H */
