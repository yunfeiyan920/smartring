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
#define APP_TASK_PRIO_GUI       ( 3 )   /* 液晶刷新：采到数据要马上看到 */
#define APP_TASK_PRIO_LED       ( 2 )   /* 七色灯 */
#define APP_TASK_PRIO_DHT11     ( 2 )   /* 温湿度：最不急 */
#define APP_TASK_PRIO_STEP      ( 2 )   /* 计步：50Hz 读 MPU6050，和 DHT11 一样不抢戏 */

/* ---------- 五个任务的栈深度（单位：字 = 4 字节） ---------- */
#define APP_TASK_STACK_UART     ( 256 )
#define APP_TASK_STACK_KEY      ( 128 )
#define APP_TASK_STACK_BEEP     ( 128 )
#define APP_TASK_STACK_GUI      ( 1024 )  /* emWin 画图 + 汉字逐点，栈要给足 */
#define APP_TASK_STACK_LED      ( 128 )
#define APP_TASK_STACK_DHT11    ( 256 )
#define APP_TASK_STACK_STEP     ( 192 )  /* 计步任务只做整数运算，栈不用太大 */

/* ---------- 串口命令字符 ---------- */
#define APP_CMD_LED_ON          '1'
#define APP_CMD_LED_OFF         '2'
#define APP_CMD_BEEP_ON         '3'
#define APP_CMD_BEEP_OFF        '4'
#define APP_CMD_ALL_OFF         '5'
#define APP_CMD_DHT11_READ      '6'
#define APP_CMD_STEP_CLEAR      '7'
#define APP_CMD_STEP_PRINT      '8'
#define APP_CMD_HELP            '?'

/* ---------- 按键事件编号（EXTI 中断发给 key_task） ---------- */
#define APP_KEY_ID_K1           ( 1 )
#define APP_KEY_ID_K2           ( 2 )

/* ---------- 全局运行状态：任务之间靠这几个标志协作 ---------- */
extern volatile uint8_t g_led_run;      /* 1 = 七色循环中，0 = 灯灭 */
extern volatile uint8_t g_beep_on;      /* 1 = 蜂鸣器 SOS 播放中，0 = 静音 */
extern volatile uint8_t g_lcd_on;       /* 1 = 液晶背光亮，0 = 背光灭 */
extern volatile uint8_t g_color_idx;    /* 当前颜色下标 0~6 */
extern volatile uint8_t g_ui_theme;     /* 界面配色 0 黑 1 蓝 2 紫 3 红（K2 切换） */
extern volatile uint8_t g_ui_page;      /* 界面页面 0 数据页 1 信息页（K1 切换） */
extern volatile uint8_t  g_mpu_ok;       /* 1 = MPU6050 在线（step_task 探测结果） */
extern volatile uint32_t g_step_count;   /* 累计步数（step_task 写，gui/uart 读） */

/* ---------- 一组温湿度数据：dht11_task -> gui_task ---------- */
typedef struct
{
    int8_t  temp_int;     /* 温度整数部分 */
    uint8_t temp_dec;     /* 温度小数部分 */
    uint8_t humi_int;     /* 湿度整数部分 */
    uint8_t humi_dec;     /* 湿度小数部分 */
    uint8_t err;          /* 0 = 成功，其余 = BSP_DHT11_ERR_xxx */
} APP_Env_t;

/* ---------- 任务间通信对象 ---------- */
extern QueueHandle_t     g_uart_rx_queue;     /* 串口收到的字节：USART1 中断 -> uart_task */
extern QueueHandle_t     g_key_event_queue;   /* 按键事件：EXTI 中断 -> key_task */
extern QueueHandle_t     g_gui_queue;         /* 温湿度数据：dht11_task -> gui_task（深度 1，只留最新） */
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
void gui_task(void *pvParameters);
void step_task(void *pvParameters);

#endif /* __APP_CONFIG_H */
