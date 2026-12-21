#include "app_config.h"
#include "app_gui.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_exti.h"
#include "bsp_usart.h"
#include "bsp_delay.h"
#include "bsp_dht11.h"
#include "bsp_mpu6050.h"
#include "bsp_ili9341_lcd.h"

/* 上电不再闪灯：直接进界面 */

/*
 * 野火指南者 STM32F103VET6 + FreeRTOS（Task10：温湿度 + 计步 + 开机时间）
 *
 *   文件分三层，和老师的工程一致：
 *     bsp_xxx.c    —— 板级驱动，只管寄存器/IO，不认业务
 *     app_config.c —— 应用层配置：任务参数、队列、全局标志
 *     xxx_task.c   —— 各个 FreeRTOS 任务，业务都在这里
 *
 *   任务              优先级  栈(字)  干什么
 *   ----------------  ------  ------  ------------------------------------
 *   uart_task         4       256     等串口队列，解析 1~8 / ? 命令
 *   key_task          3       128     K1 短按翻页 / 长按灯，K2 短按换底色 / 长按蜂鸣器
 *   beep_task         3       128     按 SOS 节奏表开关蜂鸣器
 *   gui_task          3       1024    液晶：温湿度 + 步数 + 开机时间
 *   led_task          2       128     七色循环（默认关，串口 1 打开）
 *   dht11_task        2       256     每 2s 读一次温湿度，串口打印 + 送液晶
 *   step_task         2       192     50Hz 读 MPU6050 加速度，识别走路的一拱一拱
 *
 * 上位机（串口助手 115200 8-N-1）：
 *   1 灯亮 2 灯灭 3 蜂鸣 4 停 5 全关 6 读温湿度 7 步数清零 8 读步数 ? 命令表
 */
int main(void)
{
    BaseType_t ret;

    /* 4 位全给抢占优先级，和 FreeRTOS 的优先级规则一一对应 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* 1) 只做最少的初始化就把屏点亮、把界面画出来。
     *    顺序很关键：屏排在这套板子上最容易受别的外设初始化影响，
     *    所以先点屏、先出界面，后面的外设再慢慢配。
     */
    BSP_Delay_Init();                 /* TIM2 1us 跑表，屏序列和 DHT11 都要用 */
    BSP_LED_Init();

    BSP_LCD_Init();                   /* FSMC + ILI9341 序列 + 背光 */
    BSP_LCD_Backlight(1);

    {
        APP_Env_t env0;

        env0.err      = 1u;           /* 还没采到数据，先显示占位 --.- */
        env0.temp_int = 0;
        env0.temp_dec = 0;
        env0.humi_int = 0;
        env0.humi_dec = 0;

        APP_GUI_Init();
        APP_GUI_UpdateEnv(&env0);
        APP_GUI_UpdateUptime(0u);
    }

    /* 2) 界面已经在屏上了，再配置其余外设 */
    APP_Config_Init();                /* 队列 / 信号量 */
    BSP_BEEP_Init();
    BSP_EXTI_Init();
    BSP_DHT11_Init();
    BSP_MPU6050_Init();               /* 只配 PB6/PB7 两根线，探测放到 step_task 里做 */
    BSP_USART_Init(BSP_USART_BAUDRATE);

    BSP_USART_SendString("\r\nTask10: TEMP + HUMI + STEP + UPTIME (raw LCD UI)\r\n");
    BSP_USART_SendString("1:LED ON 2:LED OFF 3:BEEP ON 4:BEEP OFF 5:ALL OFF 6:DHT11 7:STEP CLEAR 8:STEP\r\n");
    BSP_USART_SendString("K1: tap = next page, hold = 7-color LED on/off\r\n");
    BSP_USART_SendString("K2: tap = background color, hold = beep SOS on/off\r\n");

    /* 5) 创建七个任务，参数全部取自 app_config.h */
    ret  = xTaskCreate(uart_task,  "UART",  APP_TASK_STACK_UART,  NULL, APP_TASK_PRIO_UART,  NULL);
    ret |= xTaskCreate(key_task,   "KEY",   APP_TASK_STACK_KEY,   NULL, APP_TASK_PRIO_KEY,   NULL);
    ret |= xTaskCreate(beep_task,  "BEEP",  APP_TASK_STACK_BEEP,  NULL, APP_TASK_PRIO_BEEP,  NULL);
    ret |= xTaskCreate(led_task,   "LED",   APP_TASK_STACK_LED,   NULL, APP_TASK_PRIO_LED,   NULL);
    ret |= xTaskCreate(dht11_task, "DHT11", APP_TASK_STACK_DHT11, NULL, APP_TASK_PRIO_DHT11, NULL);
    ret |= xTaskCreate(step_task,  "STEP",  APP_TASK_STACK_STEP,  NULL, APP_TASK_PRIO_STEP,  NULL);
    ret |= xTaskCreate(gui_task,   "GUI",   APP_TASK_STACK_GUI,   NULL, APP_TASK_PRIO_GUI,   NULL);

    if (ret != pdPASS)                /* 任何一个建失败：堆不够，闪白灯 */
    {
        BSP_LED_FaultSignal();
    }

    BSP_LED_Off();

    /* 6) 启动调度器：正常情况下不会返回 */
    vTaskStartScheduler();

    /* 只有空闲任务都建不起来（堆耗尽）才会走到这里 */
    BSP_LCD_Clear(LCD_COLOR_RED);
    BSP_LCD_DrawString2x(10, 40, "SCHED", LCD_COLOR_WHITE, LCD_COLOR_RED);
    BSP_LCD_DrawString2x(10, 90, "RETURNED", LCD_COLOR_WHITE, LCD_COLOR_RED);
    BSP_LCD_DrawString(10, 150, "heap too small (configTOTAL_HEAP_SIZE)", LCD_COLOR_WHITE, LCD_COLOR_RED);
    BSP_LED_FaultSignal();
}

/* ===== 内存申请失败：堆不够 ===== */
void vApplicationMallocFailedHook(void)
{
    BSP_LED_FaultSignal();
}

/* ===== 任务栈溢出 ===== */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;

    BSP_LED_FaultSignal();
}

/* ===== 节拍钩子：只是活着的心跳，不画屏、不动灯 ===== */
void vApplicationTickHook(void)
{
}
