#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"

/* 串口 1：PA9 = TX，PA10 = RX，板载 CH340 转 USB，接电脑 COM 口（上位机）
 * 参数 115200 8-N-1，接收走 RXNE 接收中断
 *
 * 规则：一串输入只认最后一个字节。
 *   上位机发 "1\r\n" -> 只回显 '1'，只执行 1（灯亮）
 *   上位机发 "3\r\n" -> 只回显 '3'，只执行 3（蜂鸣器响）
 *   勾了"发送新行"也没关系，\r \n 在中断里就被丢掉了。
 * 判断方法：收到一个字节后等线路上安静 USART_TAIL_MS 毫秒没有新字节，
 * 才认为这串输入结束，取最后一个字节回显 + 执行。
 *
 * 串口命令（上位机发一个数字字符即可）：
 *   1 ：七色灯亮（红→绿→蓝→黄→紫→青→白 自动循环）
 *   2 ：七色灯灭
 *   3 ：蜂鸣器响（SOS：三短 三长 三短，循环）
 *   4 ：蜂鸣器停
 *   5 ：全部关闭（灯灭 + 蜂鸣器停）
 *   ? ：再打一次命令表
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
