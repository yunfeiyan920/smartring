#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/* ===== DHT11 温湿度传感器（单总线）=====
 * 野火指南者板上是"DHT11/DS18B20"兼容座 U16：
 *   VDD  = 3V3
 *   DATA = PE6（板上自带 4.7k 上拉到 3V3）
 *   GND  = GND
 * 注意：板子出厂默认不焊这颗传感器，要自己把 DHT11 模块插到 U16 上
 *       （或飞线：VDD→3V3、DATA→PE6、GND→GND），否则读不到会打印 no response。
 *
 * 数据格式（40 bit = 5 字节）：
 *   湿度整数、湿度小数、温度整数、温度小数、校验和
 *   校验和 = 前 4 字节相加的低 8 位
 * 采样间隔 >= 1s，本工程 2s 自动读一次。
 */

#define DHT11_PORT        GPIOE
#define DHT11_PIN         GPIO_Pin_6

/* DHT11_Read() 的返回值 */
#define DHT11_OK          0   /* 读到并通过校验 */
#define DHT11_ERR_NO_RESP 1   /* 没有响应：没插传感器 / 线没接 / 没上拉 */
#define DHT11_ERR_TIMEOUT 2   /* 等电平跳变超时：时序被打断 */
#define DHT11_ERR_CHECK   3   /* 校验和错误 */

extern uint8_t g_dht_humi_int;     /* 湿度整数  %RH */
extern uint8_t g_dht_humi_dec;     /* 湿度小数 */
extern int8_t  g_dht_temp_int;     /* 温度整数  ℃ */
extern int8_t  g_dht_temp_dec;     /* 温度小数 */
extern uint8_t g_dht_valid;        /* 1 = 最近一次读取成功 */

/* 自动打印周期（ms），DHT11 采样间隔不能小于 1s */
#define DHT11_PERIOD_MS   2000

void    DHT11_Init(void);      /* 配 PE6 + TIM2 当 1us 计数器，main 里调一次 */
uint8_t DHT11_Read(void);      /* 读一次，返回上面的宏；结果放在全局变量里 */
void    DHT11_Report(void);    /* 读一次并把结果打到串口（上位机可见） */

/* FreeRTOS 任务 5：每 DHT11_PERIOD_MS 自动读一次并打印 */
void DHT11_Task(void *pvParameters);

#endif /* __DHT11_H */
