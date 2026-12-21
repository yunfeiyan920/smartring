#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* ============================================================
 * FreeRTOS V10.4.3 配置（STM32F103VET6，72MHz，ARMCC 5）
 * 只保留本工程用到的功能，尽量省 RAM / Flash
 * ============================================================ */

/* SystemCoreClock 由 system_stm32f10x.c 维护，复位后由 SystemInit() 配成 72MHz */
extern uint32_t SystemCoreClock;

/* ---------- 调度器 ---------- */
#define configUSE_PREEMPTION                    1   /* 抢占式调度 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1   /* 用 CLZ 指令找最高优先级任务，快 */
#define configUSE_TICKLESS_IDLE                 0
#define configCPU_CLOCK_HZ                      ( SystemCoreClock )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )   /* 1ms 一个节拍 */
#define configMAX_PRIORITIES                    ( 7 )                     /* 优先级 0~6 */
#define configMINIMAL_STACK_SIZE                ( ( unsigned short ) 128 )
#define configMAX_TASK_NAME_LEN                 ( 12 )
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_TIME_SLICING                  1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_MUTEXES                       1   /* 串口打印互斥用 */
#define configUSE_RECURSIVE_MUTEXES             1   /* emWin 的 GUI_X_Lock 会嵌套加锁，必须支持递归互斥量 */
#define configUSE_COUNTING_SEMAPHORES           0
#define configUSE_QUEUE_SETS                    0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_NEWLIB_REENTRANT              0
#define configENABLE_BACKWARD_COMPATIBILITY     0
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS 0
#define configSTACK_DEPTH_TYPE                  uint16_t
#define configMESSAGE_BUFFER_LENGTH_TYPE        size_t

/* ---------- 内存：heap_4（可合并碎片，最常用） ---------- */
#define configSUPPORT_STATIC_ALLOCATION         0
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) ( 12 * 1024 ) )

/* ---------- 钩子 ---------- */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     1   /* 用 tick 钩子点灯当心跳：节拍在走 = 蓝灯慢闪 */
#define configCHECK_FOR_STACK_OVERFLOW          2   /* 任务名 + 栈尾标记双重检查 */
#define configUSE_MALLOC_FAILED_HOOK            1

/* ---------- 调试 / 统计（本例全关，省空间） ---------- */
#define configGENERATE_RUN_TIME_STATS           0
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0

/* ---------- 软件定时器（本例没用） ---------- */
#define configUSE_TIMERS                        0
#define configTIMER_TASK_PRIORITY               ( 2 )
#define configTIMER_QUEUE_LENGTH                10
#define configTIMER_TASK_STACK_DEPTH            ( configMINIMAL_STACK_SIZE )

/* ---------- 协程（不用） ---------- */
#define configUSE_CO_ROUTINES                   0
#define configMAX_CO_ROUTINE_PRIORITIES         ( 2 )

/* ============================================================
 * 中断优先级
 * STM32F103 有 4 位优先级，本工程用 NVIC_PriorityGroup_4（4 位全给抢占），
 * 所以 NVIC 里的 0~15 就是抢占优先级，数值越小越高。
 *   - 内核（PendSV / SysTick）用最低 15
 *   - 调用 FreeRTOS API 的中断，优先级必须 >= 5（数值上），否则会破坏内核临界区
 *   - 本工程 USART1 用了 xQueueSendFromISR，所以设成 6
 * ============================================================ */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY       15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY  5

#define configKERNEL_INTERRUPT_PRIORITY \
    ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* 断言失败不要闷着死等：闪白灯，一眼能看出来是"代码里的断言"而不是硬件卡住 */
extern void BSP_LED_FaultSignal(void);
#define configASSERT( x )   if( ( x ) == 0 ) { BSP_LED_FaultSignal(); }

/* ============================================================
 * 把三个内核异常挂到 FreeRTOS 移植层（port.c 里的函数改名）
 * 因此 stm32f10x_it.c 里不能再写 SVC_Handler / PendSV_Handler / SysTick_Handler
 * ============================================================ */
#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

/* ---------- 按需裁剪的 API ---------- */
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_eTaskGetState                   1

#endif /* FREERTOS_CONFIG_H */
