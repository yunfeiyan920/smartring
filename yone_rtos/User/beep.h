#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/* 蜂鸣器：BEEP = PA8，NPN 三极管驱动，IO 高电平响 */
#define BEEP_PORT   GPIOA
#define BEEP_PIN    GPIO_Pin_8

/* ===== 三短 三长 三短（SOS）节奏 =====
 * 1 个单位 = 200ms
 * 短音 1 单位、长音 3 单位、音与音间隔 1 单位
 * 字母（S/O）之间 3 单位，整组播完停 2s，然后循环
 * 想整体加快/放慢，只改 SOS_UNIT_MS 一个数
 */
#define SOS_UNIT_MS   200

extern volatile uint8_t g_beep_on;   /* 1 = SOS 循环播放中，0 = 停止 */

void BEEP_Init(void);
void BEEP_On(void);
void BEEP_Off(void);

void BEEP_SosStart(void);            /* 打开蜂鸣器（从第一声开始播） */
void BEEP_SosStop(void);             /* 立即停止并静音 */

/* FreeRTOS 任务 2：SOS 节奏（自己按节奏表延时，不再靠 1ms 中断） */
void BEEP_Task(void *pvParameters);

#endif /* __BEEP_H */
