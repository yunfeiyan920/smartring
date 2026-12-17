# FreeRTOS 五任务版：七色灯 + 蜂鸣器 + 按键 + 串口上位机 + DHT11（STM32F103 野火指南者）

这是"中断版（`..\yone`）"改写成的 **FreeRTOS 多任务版**，工程目录和昨天那套并排放在同一层：

```
D:\yy-demo\Demo_Code\smartring\
├── yone\        昨天的 SysTick 中断版（原样保留，没动）
└── yone_rtos\   本版：FreeRTOS 五个子任务
```

已用 Keil 命令行编译通过：**0 Error(s), 0 Warning(s)**
（Code≈12.2 KB，ZI-data=13556 B，其中 12KB 是 FreeRTOS 堆）

## 一、五个子任务

| 任务 | 函数 | 优先级 | 栈(字) | 周期 / 触发 | 干什么 |
|------|------|-------|-------|------------|--------|
| USART | `USART_Task` | 4 | 256 | 阻塞等队列 | 收到命令 → 回显 → 执行 |
| KEY | `KEY_Task` | 3 | 128 | 每 20ms | 扫 K1/K2，切换灯和蜂鸣器 |
| BEEP | `BEEP_Task` | 3 | 128 | SOS 节奏表 | 按"三短三长三短"开关 PA8 |
| LED | `LED_Task` | 2 | 128 | 每 400ms | 七色循环换色 |
| DHT11 | `DHT11_Task` | 2 | 256 | 每 2s | 读温湿度并打印一行 |

优先级按"谁急谁高"排：串口响应要快，所以最高；灯和温湿度最不着急，排在最后。所有任务平时都在 `vTaskDelay` 里睡觉，不会空转占 CPU。

## 二、中断版 → FreeRTOS 版，改了什么

| 原来的做法（`yone`） | 现在的做法（`yone_rtos`） | 为什么 |
|---------------------|--------------------------|--------|
| SysTick 1ms 中断里数 400 个节拍换色 | `LED_Task` 里 `vTaskDelay(400)` | 不用软件分频，延时期间 CPU 让给别的任务 |
| SysTick 里每 1ms 递减 `s_left` 播 SOS | `BEEP_Task` 按节奏表自己延时（20ms 一小步查标志） | 中断里不再有任何业务逻辑 |
| K1/K2 用 EXTI0 / EXTI15_10 外部中断 | `KEY_Task` 每 20ms 扫描 + 边沿判断 | 不用配 EXTI，20ms 采样天然消抖，也不占中断 |
| 串口中断"只保留最后一个字节"，主循环等 50ms 线路空闲 | 中断里 `xQueueSendFromISR` 丢进队列，`USART_Task` 取 | 有队列就不会丢字节，发 "123" 会依次执行 1、2、3 |
| `main()` 里一个大 `while(1)` 轮询 | `vTaskStartScheduler()` 后由调度器接管 | 这就是 RTOS 的意义 |
| 打印没有互斥（可能互相插字） | 串口发送加了互斥锁，一行字符串一次发完 | 两个任务同时打印也不会串行 |

原来的 `systick.c / systick.h` 已经从工程里和目录里都删掉了（换 FreeRTOS 接管 SysTick），
现在 `User` 目录里只有上表这些文件，不会和 FreeRTOS 的 `SysTick_Handler` 冲突。
需要旧版时基做对照的话，去 `..\yone\User\systick.c` 看，那边没动。

## 三、串口命令（串口助手 115200 8-N-1）

| 发送 | 动作 | 回显 |
|------|------|------|
| `1` | 七色灯亮（红→绿→蓝→黄→紫→青→白 每 400ms 换一色） | `1 -> LED ON` |
| `2` | 灯灭 | `2 -> LED OFF` |
| `3` | 蜂鸣器 SOS 循环 | `3 -> BEEP ON` |
| `4` | 蜂鸣器停（20ms 内静音） | `4 -> BEEP OFF` |
| `5` | 全部关闭 | `5 -> ALL OFF` |
| `6` | 立刻读一次温湿度 | `[DHT11] Temp=25.3 C  Humi=45.0 %RH` |
| `?` | 命令表 | 命令表 |

自动打印：每 2s 一行温湿度，不用发命令。上电打印：

```
==== FreeRTOS 5 tasks on STM32F103 ====
Baud 115200 8-N-1.
1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF  6:DHT11
KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help
```

## 四、FreeRTOS 配置要点（`User/FreeRTOSConfig.h`）

```c
configCPU_CLOCK_HZ      SystemCoreClock      /* 72MHz */
configTICK_RATE_HZ      1000                 /* 1 个 tick = 1ms */
configMAX_PRIORITIES    7                    /* 优先级 0~6 */
configTOTAL_HEAP_SIZE   12 * 1024            /* heap_4，够 5 个任务用 */
configCHECK_FOR_STACK_OVERFLOW  2            /* 栈溢出会停在钩子函数里 */
configUSE_MUTEXES       1                    /* 串口打印 + DHT11 总线互斥 */
configUSE_TIMERS        0                    /* 不用软件定时器，省 Flash/RAM */
```

### 中断优先级（最关键的一条）

本工程用 **`NVIC_PriorityGroup_4`**（4 位全给抢占），于是 NVIC 里的 0~15 就是抢占优先级：

| 中断 | 优先级 | 说明 |
|------|-------|------|
| 内核 PendSV / SysTick | 15 | FreeRTOS 自己配，最低 |
| USART1 | **6** | 用了 `xQueueSendFromISR`，**必须 >= 5**，否则会打断内核临界区导致队列错乱 |

`configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5`，写 `configASSERT` 时 FreeRTOS 也会帮你检查这一条。

### 三个内核异常归 FreeRTOS 管

```c
#define vPortSVCHandler     SVC_Handler
#define xPortPendSVHandler  PendSV_Handler
#define xPortSysTickHandler SysTick_Handler
```

所以 `stm32f10x_it.c` 里**不能再写这三个函数**（本工程已经删掉），否则链接报 multiply defined symbol。

## 五、DHT11 在 RTOS 里怎么保证时序

DHT11 靠脉宽区分 0/1（26~28µs = 0，70µs = 1），RTOS 的任务切换会把这个时序拖歪，处理办法是分层：

1. **起始信号 20ms**：用 `vTaskDelay(20)` 而不是死等 —— 总线照样被拉低，CPU 去跑别的任务；
2. **应答 + 40 bit（约 4ms）**：`vTaskSuspendAll()` 挂起调度器，读完再 `xTaskResumeAll()`。
   挂起调度器**不影响中断**，串口字节照样进队列，一个都不会丢；
3. **总线互斥**：温湿度任务和串口任务的 `6` 号命令都会读同一根单总线，用互斥锁排队；
4. **微秒时间**：借空闲的 TIM2 做 1MHz 跑表（72 分频，不开中断，只读 CNT）。

## 六、文件结构

```
yone_rtos\
├── Libraries\
│   ├── CMSIS\          内核 + 启动文件（原样）
│   ├── FWlib\          标准外设库（原样）
│   └── FreeRTOS\       ★ 新增：FreeRTOS V10.4.3 内核
│       ├── include\    FreeRTOS.h / task.h / queue.h / semphr.h ...
│       ├── port\       port.c / portmacro.h（RVDS ARM_CM3，给 ARMCC 用）
│       └── src\        tasks.c / queue.c / list.c / heap_4.c
├── Project\RVMDK（uv4）\iSO-STM32.uvprojx
├── Output\Hex_ZH.hex   已编译，可直接下载
└── User\
    ├── main.c          创建 5 个任务 + 启动调度器 + 两个钩子函数
    ├── FreeRTOSConfig.h★ FreeRTOS 配置
    ├── led.h/.c        任务 1：七色循环
    ├── beep.h/.c       任务 2：SOS 节奏
    ├── key.h/.c        任务 3：按键扫描
    ├── usart.h/.c      任务 4：队列接收 + 命令解析（含发送互斥锁）
    ├── dht11.h/.c      任务 5：温湿度采集 + 格式化打印
    ├── stm32f10x_it.c  只剩内核异常，SVC/PendSV/SysTick 交给 FreeRTOS
    └── stm32f10x_conf.h
```

## 七、引脚

| 功能 | 引脚 | 说明 |
|------|------|------|
| LED_R / G / B | PB5 / PB0 / PB1 | 共阳极，低电平点亮 |
| 蜂鸣器 | PA8 | 高电平响 |
| K1 / K2 | PA0 / PC13 | 上拉输入，按下为低 |
| DHT11 DATA | PE6 | 单总线，板上 4.7k 上拉（传感器出厂不焊，需自己插） |
| USART1 TX / RX | PA9 / PA10 | 115200 8-N-1，经 CH340 接电脑 |

## 八、上板验证

1. Keil 打开 `Project\RVMDK（uv4）\iSO-STM32.uvprojx`，编译 0 error 0 warning，下载 `Output\Hex_ZH.hex`；
2. 串口助手 115200 8-N-1，打开应看到开机说明和每 2s 一行温湿度；
3. 发 `1` / `3`：灯开始七色循环、蜂鸣器三短三长三短；发 `5`：全部停；
4. 按 K1 切灯、按 K2 切蜂鸣器，和串口命令互不影响（都改同一组标志）；
5. 若一直 `no response`：检查 DHT11 是否插在 U16 座上、DATA 是否 PE6。

## 九、可能踩的坑

| 现象 | 原因 / 处理 |
|------|------------|
| 编译报 `multiply defined symbol SysTick_Handler` | `stm32f10x_it.c` 里又写了 SysTick/PendSV/SVC |
| 编译报 `cannot open source input file "FreeRTOS.h"` | Include Paths 要含 `..\..\Libraries\FreeRTOS\include` 和 `..\..\Libraries\FreeRTOS\port` |
| 跑到 `vApplicationMallocFailedHook` 里出不来 | 堆不够，把 `configTOTAL_HEAP_SIZE` 调大 |
| 跑到 `vApplicationStackOverflowHook` 里出不来 | 某个任务栈小了，把 `xTaskCreate` 的栈深度调大 |
| 串口一发命令就进 HardFault | 多半是 USART1 中断优先级 < 5，改成 6 |
| 温湿度时好时坏 | 杜邦线太长 / 接触不良；或者把 DHT11 任务的优先级提到 3 以上 |

## 十、想继续加任务

在 `main.c` 里照着写就行：

```c
xTaskCreate(My_Task, "MY", 128, NULL, 2, NULL);   /* 名字 8 字符内、栈 128 字、优先级 2 */
```

新任务里必须有 `for(;;)` 且一定要有阻塞（`vTaskDelay` / 等队列 / 等信号量），
否则同优先级的任务会被它饿死（空闲任务也跑不到，看门狗会复位）。
