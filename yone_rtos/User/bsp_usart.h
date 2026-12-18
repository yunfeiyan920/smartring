#ifndef __BSP_USART_H
#define __BSP_USART_H

#include "stm32f10x.h"

/* 串口1（板载 CH340，插 USB 就能在串口调试助手里看到）
 *   TX = PA9   RX = PA10   115200 8-N-1
 * 接收：RXNE 中断把字节丢进 g_uart_rx_queue，交给 uart_task 解析
 * 发送：带互斥锁，多个任务同时打印也不会串行
 */
#define BSP_USART           USART1
#define BSP_USART_CLK       RCC_APB2Periph_USART1
#define BSP_USART_GPIO_CLK  RCC_APB2Periph_GPIOA
#define BSP_USART_TX_PORT   GPIOA
#define BSP_USART_TX_PIN    GPIO_Pin_9
#define BSP_USART_RX_PORT   GPIOA
#define BSP_USART_RX_PIN    GPIO_Pin_10
#define BSP_USART_BAUDRATE  115200

void BSP_USART_Init(uint32_t baudrate);

/* 一次性发完一整条，不会被别的任务插进来 */
void BSP_USART_SendString(const char *str);

#endif /* __BSP_USART_H */
