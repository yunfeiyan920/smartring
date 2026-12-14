#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"

/* 串口 1：PA9 = TX，PA10 = RX，板载 CH340 转 USB，接电脑 COM 口
 * 参数 115200 8-N-1，接收走 RXNE 接收中断（Task06）
 *
 * 规则：一串输入只认最后一个字节。
 *   发 "123" -> 只回显 3，只执行 3（灯变蓝）
 *   发 "345" -> 只回显 5，只执行 5（灯变青）
 *   发单个 'A' -> 回显 A，切换自动循环
 * 判断方法：收到一个字节后等线路上安静 USART_TAIL_MS 毫秒没有新字节，
 * 才认为这串输入结束，取最后一个字节回显 + 执行。
 *
 * 串口命令（不区分大小写，发一个字符即可）：
 *   1~7 ：直接点亮固定颜色 红/绿/蓝/黄/紫/青/白
 *   0   ：灯灭
 *   A   ：七色自动循环 开 / 关（与 KEY1 同一套逻辑）
 *   B   ：蜂鸣器 SOS（三短 三长 三短）播放 / 停止（与 KEY2 同一套逻辑）
 *   ?   ：再打一次命令表
 */
#define USART1_PORT       GPIOA
#define USART1_TX_PIN     GPIO_Pin_9
#define USART1_RX_PIN     GPIO_Pin_10

#define USART1_BAUD       115200

/* 输入结束判据：这么久没有新字节，就把最后一个字节当成完整输入 */
#define USART_TAIL_MS     50

void USART1_Init(uint32_t baud);
void USART_SendByte(uint8_t ch);
void USART_SendString(const char *str);
void USART_Cmd_Handler(uint8_t ch);      /* 串口命令解析，主循环里调用 */
void USART_Poll(void);                   /* 主循环里调用：输入结束后取最后一个字节回显+执行 */

#endif /* __USART_H */
