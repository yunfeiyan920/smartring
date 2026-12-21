#include "app_config.h"

/* ===== 全局运行状态 ===== */
volatile uint8_t g_led_run   = 0;   /* 上电默认灯灭 */
volatile uint8_t g_beep_on   = 0;   /* 上电默认静音 */
volatile uint8_t g_lcd_on    = 1;   /* 上电默认屏幕亮 */
volatile uint8_t g_color_idx = 0;
volatile uint8_t g_ui_theme  = 1;   /* 界面配色：0 黑底 1 蓝底 2 紫底 3 红底（默认蓝，一眼看得出背光） */
volatile uint8_t g_ui_page   = 0;   /* 界面页面：0 数据页（温湿度+开机时间）1 信息页（校名+姓名） */
volatile uint8_t  g_mpu_ok     = 0;   /* MPU6050 在线标志：step_task 探测成功置 1 */
volatile uint32_t g_step_count = 0;   /* 累计步数：上电从 0 开始数 */

/* ===== 任务间通信对象 ===== */
QueueHandle_t     g_uart_rx_queue   = NULL;
QueueHandle_t     g_key_event_queue = NULL;
QueueHandle_t     g_gui_queue       = NULL;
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

    /* 温湿度数据队列：深度只要 1，dht11_task 用 xQueueOverwrite 覆盖写，
     * gui_task 永远拿到"最新一次"的采集结果，不会积压
     */
    g_gui_queue = xQueueCreate(1, sizeof(APP_Env_t));

    configASSERT(g_uart_rx_queue   != NULL);
    configASSERT(g_key_event_queue != NULL);
    configASSERT(g_uart_tx_mutex   != NULL);
    configASSERT(g_dht11_read_sem  != NULL);
    configASSERT(g_gui_queue       != NULL);
}
