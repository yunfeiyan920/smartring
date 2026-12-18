#include "app_config.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_exti.h"
#include "bsp_usart.h"
#include "bsp_delay.h"
#include "bsp_dht11.h"

/*
 * 野火指南者 STM32F103VET6 + FreeRTOS 五个子任务（Task09_FreeRTOSMulti）
 *
 *   文件分三层，和老师的工程一致：
 *     bsp_xxx.c   —— 板级驱动，只管寄存器/IO，不认业务
 *     app_config.c—— 应用层配置：任务参数、队列、信号量、全局标志
 *     xxx_task.c  —— 各个 FreeRTOS 任务，业务都在这里
 *
 *   任务              优先级  栈(字)  干什么
 *   ----------------  ------  ------  ------------------------------------
 *   uart_task         4       256     等串口队列，解析 1~6 / ? 命令
 *   key_task          3       128     等 EXTI 事件，消抖后开关灯/蜂鸣器
 *   beep_task         3       128     按 SOS 节奏表开关蜂鸣器
 *   led_task          2       128     七色循环，每 400ms 换一色
 *   dht11_task        2       256     每 2s 读一次温湿度并打印
 *
 * 上位机（串口助手 115200 8-N-1）：
 *   1 灯亮  2 灯灭  3 蜂鸣器响  4 蜂鸣器停  5 全部关闭  6 读温湿度  ? 命令表
 */
int main(void)
{
    BaseType_t ret;

    /* 4 位全给抢占优先级，和 FreeRTOS 的优先级规则一一对应
     * （NVIC 里 0~15，数值越小优先级越高）
     */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* 1) 先建队列/信号量：后面开中断时才有人接数据 */
    APP_Config_Init();

    /* 2) 再初始化各个外设 */
    BSP_Delay_Init();                 /* TIM2 1us 跑表，DHT11 要用 */
    BSP_LED_Init();
    BSP_BEEP_Init();
    BSP_EXTI_Init();                  /* 开 EXTI 中断，事件进 g_key_event_queue */
    BSP_DHT11_Init();
    BSP_USART_Init(BSP_USART_BAUDRATE);

    /* 3) 上电说明：任务还没跑，这里打印不会和任务抢串口 */
    BSP_USART_SendString("\r\n");
    BSP_USART_SendString("==== Task09_FreeRTOSMulti : 5 tasks on STM32F103 ====\r\n");
    BSP_USART_SendString("Baud 115200 8-N-1.\r\n");
    BSP_USART_SendString("1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF  6:DHT11\r\n");
    BSP_USART_SendString("KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help\r\n");

    /* 4) 创建五个任务，参数全部取自 app_config.h */
    ret  = xTaskCreate(uart_task,  "UART",  APP_TASK_STACK_UART,  NULL, APP_TASK_PRIO_UART,  NULL);
    ret |= xTaskCreate(key_task,   "KEY",   APP_TASK_STACK_KEY,   NULL, APP_TASK_PRIO_KEY,   NULL);
    ret |= xTaskCreate(beep_task,  "BEEP",  APP_TASK_STACK_BEEP,  NULL, APP_TASK_PRIO_BEEP,  NULL);
    ret |= xTaskCreate(led_task,   "LED",   APP_TASK_STACK_LED,   NULL, APP_TASK_PRIO_LED,   NULL);
    ret |= xTaskCreate(dht11_task, "DHT11", APP_TASK_STACK_DHT11, NULL, APP_TASK_PRIO_DHT11, NULL);

    if (ret != pdPASS)                /* 任何一个建失败：堆不够，停在这里 */
    {
        while (1)
        {
        }
    }

    /* 5) 启动调度器：正常情况下不会返回 */
    vTaskStartScheduler();

    /* 能走到这里说明空闲任务都没建起来（堆内存不够） */
    while (1)
    {
    }
}

/* ===== 内存申请失败：堆不够（configTOTAL_HEAP_SIZE 给小了）===== */
void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    while (1)
    {
    }
}

/* ===== 任务栈溢出：调大对应任务的栈深度 ===== */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    while (1)
    {
    }
}
