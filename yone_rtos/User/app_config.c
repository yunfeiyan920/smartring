#include "app_config.h"

/* ===== 全局运行状态 ===== */
volatile uint8_t g_led_run   = 0;   /* 上电默认灯灭 */
volatile uint8_t g_beep_on   = 0;   /* 上电默认静音 */
volatile uint8_t g_color_idx = 0;

/* ===== 任务间通信对象 ===== */
QueueHandle_t     g_uart_rx_queue   = NULL;
QueueHandle_t     g_key_event_queue = NULL;
SemaphoreHandle_t g_uart_tx_mutex   = NULL;
SemaphoreHandle_t g_dht11_read_sem  = NULL;

/* 先把"通信管道"建好，再让各个 BSP 去开中断：
 * 顺序反了的话，中断先来、队列还不存在，xQueueSendFromISR 会往空句柄里写
 */
void APP_Config_Init(void)
{
    /* 串口字节队列：深度 32，一次最多缓存 32 个还没处理的字节 */
    g_uart_rx_queue = xQueueCreate(32, sizeof(uint8_t));

    /* 按键事件队列：深度 8，按键不会按这么快 */
    g_key_event_queue = xQueueCreate(8, sizeof(uint8_t));

    /* 串口发送互斥锁：uart_task 和 dht11_task 都会打印 */
    g_uart_tx_mutex = xSemaphoreCreateMutex();

    /* 二值信号量：串口发 '6' 给一次，dht11_task 收到就立刻采一次 */
    g_dht11_read_sem = xSemaphoreCreateBinary();

    configASSERT(g_uart_rx_queue   != NULL);
    configASSERT(g_key_event_queue != NULL);
    configASSERT(g_uart_tx_mutex   != NULL);
    configASSERT(g_dht11_read_sem  != NULL);
}
