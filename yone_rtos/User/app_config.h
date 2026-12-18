#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/* ============================================================
 * 应用层配置：任务参数、任务间通信对象、全局运行状态
 * 名字、层次都按老师的工程来：bsp_xxx.c 是驱动，xxx_task.c 是任务，
 * 两边共用的东西全放这里，改优先级 / 栈大小只改一处
 * ============================================================ */

/* ---------- 五个任务的优先级（数值越大越高） ---------- */
#define APP_TASK_PRIO_UART      ( 4 )   /* 串口命令：要最快响应上位机 */
#define APP_TASK_PRIO_KEY       ( 3 )   /* 按键 */
#define APP_TASK_PRIO_BEEP      ( 3 )   /* 蜂鸣器节奏 */
#define APP_TASK_PRIO_LED       ( 2 )   /* 七色灯 */
#define APP_TASK_PRIO_DHT11     ( 2 )   /* 温湿度：最不急 */

/* ---------- 五个任务的栈深度（单位：字 = 4 字节） ---------- */
#define APP_TASK_STACK_UART     ( 256 )
#define APP_TASK_STACK_KEY      ( 128 )
#define APP_TASK_STACK_BEEP     ( 128 )
#define APP_TASK_STACK_LED      ( 128 )
#define APP_TASK_STACK_DHT11    ( 256 )

/* ---------- 串口命令字符 ---------- */
#define APP_CMD_LED_ON          '1'
#define APP_CMD_LED_OFF         '2'
#define APP_CMD_BEEP_ON         '3'
#define APP_CMD_BEEP_OFF        '4'
#define APP_CMD_ALL_OFF         '5'
#define APP_CMD_DHT11_READ      '6'
#define APP_CMD_HELP            '?'

/* ---------- 按键事件编号（EXTI 中断发给 key_task） ---------- */
#define APP_KEY_ID_K1           ( 1 )
#define APP_KEY_ID_K2           ( 2 )

/* ---------- 全局运行状态：任务之间靠这几个标志协作 ---------- */
extern volatile uint8_t g_led_run;      /* 1 = 七色循环中，0 = 灯灭 */
extern volatile uint8_t g_beep_on;      /* 1 = 蜂鸣器 SOS 播放中，0 = 静音 */
extern volatile uint8_t g_color_idx;    /* 当前颜色下标 0~6 */

/* ---------- 任务间通信对象 ---------- */
extern QueueHandle_t     g_uart_rx_queue;     /* 串口收到的字节：USART1 中断 -> uart_task */
extern QueueHandle_t     g_key_event_queue;   /* 按键事件：EXTI 中断 -> key_task */
extern SemaphoreHandle_t g_uart_tx_mutex;     /* 串口发送互斥锁 */
extern SemaphoreHandle_t g_dht11_read_sem;    /* 串口发 '6' 时唤醒 dht11_task 立即采集 */

/* 创建上面这些队列和信号量，必须在任何 BSP 初始化之前调用 */
void APP_Config_Init(void);

/* ---------- 五个任务入口 ---------- */
void led_task(void *pvParameters);
void beep_task(void *pvParameters);
void key_task(void *pvParameters);
void uart_task(void *pvParameters);
void dht11_task(void *pvParameters);

#endif /* __APP_CONFIG_H */
