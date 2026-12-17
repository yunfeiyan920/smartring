#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"

/* 串口 1：PA9 = TX，PA10 = RX，板载 CH340 转 USB，接电脑 COM 口（上位机）
 * 参数 115200 8-N-1
 *
 * RTOS 版接收方式（和上一版最大的区别）：
 *   USART1_IRQHandler 收到一个字节就直接丢进队列（xQueueSendFromISR），
 *   几微秒返回，一个字节都不会丢；
 *   USART_Task 平时阻塞在队列上（不占 CPU），队列有数据才被唤醒去解析。
 *   上一版为了不丢字节搞的"只认最后一个字节 + 50ms 安静判据"这里就不需要了，
 *   发 "123" 会依次执行 1、2、3。
 *
 * 串口命令（上位机发一个字符即可）：
 *   1 ：七色灯亮（红→绿→蓝→黄→紫→青→白 自动循环）
 *   2 ：七色灯灭
 *   3 ：蜂鸣器响（SOS：三短 三长 三短，循环）
 *   4 ：蜂鸣器停
 *   5 ：全部关闭（灯灭 + 蜂鸣器停）
 *   6 ：立刻读一次温湿度
 *   ? ：再打一次命令表
 */
#define USART1_PORT       GPIOA
#define USART1_TX_PIN     GPIO_Pin_9
#define USART1_RX_PIN     GPIO_Pin_10

#define USART1_BAUD       115200

/* 接收队列深度：一次最多缓存 32 个没处理的字节 */
#define USART_RX_QUEUE_LEN   32

void USART1_Init(uint32_t baud);
void USART_SendByte(uint8_t ch);
void USART_SendString(const char *str);
void USART_Cmd_Handler(uint8_t ch);      /* 命令解析，串口任务里调用 */

/* FreeRTOS 任务 4：等队列 → 回显 → 执行命令 */
void USART_Task(void *pvParameters);

#endif /* __USART_H */
