#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "usart.h"
#include "dht11.h"

/*
 * 野火指南者 STM32F103VET6 + FreeRTOS 五个子任务
 *
 *   任务              优先级  栈(字)  干什么
 *   ----------------  ------  ------  ------------------------------------
 *   USART_Task        4       256     等串口队列，解析 1~6 / ? 命令
 *   KEY_Task          3       128     每 20ms 扫描 K1、K2
 *   BEEP_Task         3       128     按 SOS 节奏表开关蜂鸣器
 *   LED_Task          2       128     七色循环，每 400ms 换一色
 *   DHT11_Task        2       256     每 2s 读一次温湿度并打印
 *
 * 稳妥起见任务优先级按"谁急谁高"排：串口响应最快，按键次之，
 * 灯和温湿度的实时性要求最低。灯灭/蜂鸣器静音时任务都在延时里睡觉，
 * 不会空转占 CPU。
 *
 * 上位机（串口助手 115200 8-N-1）：
 *   1 灯亮  2 灯灭  3 蜂鸣器响  4 蜂鸣器停  5 全部关闭  6 读温湿度  ? 命令表
 */
int main(void)
{
    /* 用分组 4：4 位全部给抢占优先级，和 FreeRTOS 的优先级规则一一对应
     * （NVIC 里的 0~15 就是抢占优先级，数值越小越高）
     */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* 外设先初始化：任务一跑起来就要用这些 IO */
    LED_Init();
    BEEP_Init();
    KEY_Init();
    DHT11_Init();
    USART1_Init(USART1_BAUD);

    /* 上电说明，任务启动前由 main 打印，不会和任务抢串口 */
    USART_SendString("\r\n");
    USART_SendString("==== FreeRTOS 5 tasks on STM32F103 ====\r\n");
    USART_SendString("Baud 115200 8-N-1.\r\n");
    USART_SendString("1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF  6:DHT11\r\n");
    USART_SendString("KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help\r\n");

    /* 创建五个子任务：成功返回 pdPASS */
    if (xTaskCreate(USART_Task, "USART", 256, NULL, 4, NULL) != pdPASS)
    {
        while (1) { }
    }

    if (xTaskCreate(KEY_Task, "KEY", 128, NULL, 3, NULL) != pdPASS)
    {
        while (1) { }
    }

    if (xTaskCreate(BEEP_Task, "BEEP", 128, NULL, 3, NULL) != pdPASS)
    {
        while (1) { }
    }

    if (xTaskCreate(LED_Task, "LED", 128, NULL, 2, NULL) != pdPASS)
    {
        while (1) { }
    }

    if (xTaskCreate(DHT11_Task, "DHT11", 256, NULL, 2, NULL) != pdPASS)
    {
        while (1) { }
    }

    /* 启动调度器：正常情况下不会返回 */
    vTaskStartScheduler();

    /* 能走到这里说明堆内存不够，任务没启动起来 */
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
