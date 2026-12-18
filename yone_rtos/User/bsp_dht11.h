#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f10x.h"

/* DHT11 温湿度（板上丝印 U16：可插 DHT11 或 DS18B20，出厂默认不焊）
 *   DATA = PE6，板上自带 4.7k 上拉
 * 单总线时序是微秒级的，靠 bsp_delay.c 里 TIM2 的 1us 跑表来量
 */
#define BSP_DHT11_PORT      GPIOE
#define BSP_DHT11_PIN       GPIO_Pin_6
#define BSP_DHT11_GPIO_CLK  RCC_APB2Periph_GPIOE

/* 返回值 */
#define BSP_DHT11_OK            ( 0 )
#define BSP_DHT11_ERR_NO_RESP   ( 1 )   /* 从机没应答：没插传感器 / 线接错 */
#define BSP_DHT11_ERR_TIMEOUT   ( 2 )   /* 读 bit 超时 */
#define BSP_DHT11_ERR_CHECK     ( 3 )   /* 校验和对不上 */

void    BSP_DHT11_Init(void);

/* 读一次。只能在任务里调用（内部用 vTaskDelay 发起始信号、
 * 用 vTaskSuspendAll 保护 40bit 的时序）。
 * 返回 BSP_DHT11_OK 时，四个输出参数才有效。
 */
uint8_t BSP_DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                       int8_t  *temp_int, int8_t  *temp_dec);

#endif /* __BSP_DHT11_H */
