# Task10_EmWinSmartBandUI：七色灯 + 蜂鸣器 + 按键 + 串口 + DHT11 + 液晶（emWin，STM32F103 野火指南者）

工程目录、Keil 分组的名字和层次都按老师的 `iSO-STM32 / Task10_EmWinSmartBandUI` 来：

```
Project: iSO-STM32
Target : Task10_EmWinSmartBandUI
  ├── STARTUP
  ├── CMSIS
  ├── FWLB          （含 stm32f10x_fsmc.c，液晶要用）
  ├── USER          main.c / bsp_*.c / app_config.c / app_gui.c / *_task.c / stm32f10x_it.c
  ├── FreeRTOS/src  tasks.c / queue.c / list.c / heap_4.c
  ├── FreeRTOS/port port.c
  ├── StemWin/Config  GUIConf.c / LCDConf_FlexColor.c（+ 两个 .h）
  ├── StemWin/OS      GUI_X_FreeRTOS.c
  ├── StemWin/Win     emWin 头文件（GUI.h / WM.h / DIALOG.h / GUIDRV_FlexColor.h ...）
  └── StemWin/Lib     STemWin532_CM3_OS_Keil.lib
```

> Keil 里那四个 `StemWin/*` 是 `.uvprojx` 里登记的虚拟分组，磁盘上建文件夹不会自己出现。
> 现在库和配置文件都落到了 `Libraries\STemWin\`，分组也建好了，打开工程就能看到。

代码分三层：

| 层 | 文件 | 职责 |
|----|------|------|
| 板级驱动 | `bsp_led.c` `bsp_delay.c` `bsp_exti.c` `bsp_beep.c` `bsp_usart.c` `bsp_dht11.c` `bsp_ili9341_lcd.c` | 只碰寄存器和 IO，不认业务、不打印 |
| 应用配置 | `app_config.c/.h` | 任务优先级/栈深、队列与信号量、全局运行标志，全工程只在这里定义一次 |
| 界面 | `app_gui.c` | emWin 画的液晶版面：标题栏、学校、姓名、温湿度数值、状态行 |
| 任务 | `led_task.c` `beep_task.c` `key_task.c` `uart_task.c` `dht11_task.c` `gui_task.c` | 所有业务逻辑都在任务里 |
| 图形库 | `Libraries\STemWin\` | STemWin 5.32（OS 版）+ 本工程的 Config / OS 对接层 |

已用 Keil 命令行编译通过：**0 Error(s), 0 Warning(s)**
（`Code=39564  RO-data=15340  RW-data=500  ZI-data=24316`，其中 12KB 是 FreeRTOS 堆、10KB 是 emWin 内存池）

## 一、六个子任务

| 任务 | 函数 | 优先级 | 栈(字) | 触发方式 | 干什么 |
|------|------|-------|-------|---------|--------|
| UART | `uart_task` | 4 | 256 | 阻塞等 `g_uart_rx_queue` | 解析 1~6 / ?，回显并改标志 |
| KEY | `key_task` | 3 | 128 | 阻塞等 `g_key_event_queue` | 等 EXTI 事件 → 消抖 → K1 开关屏幕、K2 开关蜂鸣器 |
| BEEP | `beep_task` | 3 | 128 | 标志 + 节奏表 | 按 SOS（三短三长三短）开关 PA8 |
| GUI | `gui_task` | 3 | 768 | 阻塞等 `g_gui_queue` | emWin 初始化 + 画界面 + 刷新温湿度 |
| LED | `led_task` | 2 | 128 | 每 400ms | 七色循环换色 |
| DHT11 | `dht11_task` | 2 | 256 | 2s 超时或 `g_dht11_read_sem` | 读温湿度，串口打印一行 + 送液晶 |

优先级按"谁急谁高"：串口要最快响应，灯和温湿度最不着急。平时全部睡在 `vTaskDelay` / 队列上，不空转占 CPU。参数都在 `app_config.h` 里，改一处就行。

## 二、和昨天那套（`..\yone` 中断版）的区别

| 昨天的做法（`yone`） | 现在的做法 | 为什么 |
|---------------------|-----------|--------|
| SysTick 1ms 中断里数 400 个节拍换色 | `led_task` 里 `vTaskDelay(400)` | 不用软件分频，睡觉时 CPU 让给别人 |
| SysTick 里每 1ms 递减 `s_left` 播 SOS | `beep_task` 按节奏表延时（20ms 一小步查标志） | 中断里不再有任何业务 |
| 串口中断"只留最后一个字节" + 50ms 线路空闲判据 | 中断 `xQueueSendFromISR` 丢队列，`uart_task` 一个个取 | 有队列不丢字节，发 "123" 会依次执行 1、2、3 |
| 按键 EXTI 中断里直接改标志 | EXTI 只丢键号进队列，`key_task` 消抖后处理 | 中断越短越好，业务归任务 |
| `main()` 一个 `while(1)` 轮询 | `vTaskStartScheduler()` 交给调度器 | 这就是 RTOS 的意义 |
| 打印无互斥，可能互相插字 | `bsp_usart.c` 里发送带互斥锁，整行一次发完 | 两个任务同时打印也不串行 |
| SysTick 自己做 1ms 时基 | 时基归 FreeRTOS，`systick.c/.h` 已删除 | 否则 `SysTick_Handler` 重复定义 |

## 三、串口命令（串口助手 115200 8-N-1）

| 发送 | 动作 | 回显 |
|------|------|------|
| `1` | 七色灯亮（红→绿→蓝→黄→紫→青→白，每 400ms 一换） | `1 -> LED ON` |
| `2` | 灯灭 | `2 -> LED OFF` |
| `3` | 蜂鸣器 SOS 循环 | `3 -> BEEP ON` |
| `4` | 蜂鸣器停（20ms 内静音） | `4 -> BEEP OFF` |
| `5` | 全部关闭（灯 + 蜂鸣器） | `5 -> ALL OFF` |
| `6` | 立刻采一次温湿度（给 `g_dht11_read_sem`） | `6 -> read DHT11 now` + 一行数据 |
| `?` | 命令表 | 命令表 |

自动打印：每 2s 一行 `[DHT11] Temp=25.3 C  Humi=45.0 %RH`，不用发命令。
板上 **K1 开关液晶屏幕**（切背光，只动 PD12，不碰 FSMC）、**K2 开关蜂鸣器**；七色灯用串口 `1` / `2` 控制，两边互不影响。

## 四、液晶屏显示什么（emWin，320x240 横屏）

屏幕（野火 3.2 寸 ILI9341，走 FSMC）上电后显示：

```
┌──────────────────────────────┐
│      内蒙古民族大学          │  ← emWin 渐变标题栏（深蓝→蓝）
│           云飞炎             │  ← 姓名（黄字）
├──────────────────────────────┤
│  温度        25.3 C          │  ← GUI_Font24B_ASCII 粗体
│  湿度        45.0 %RH        │
├──────────────────────────────┤
│  DHT11 OK (PE6)              │  ← 传感器状态，出错变红字
│   Task10_EmWinSmartBandUI    │
└──────────────────────────────┘
```

### emWin 在这块屏上是怎么跑起来的

| 环节 | 谁做 | 说明 |
|------|------|------|
| 内存池 | `GUIConf.c` → `GUI_X_Config()` | 片内 RAM 划 10KB 给 `GUI_ALLOC`（原版用外部 SRAM，本工程没初始化 SRAM，已改） |
| 驱动注册 | `LCDConf_FlexColor.c` → `LCD_X_Config()` | `GUI_DEVICE_CreateAndLink(GUIDRV_FLEXCOLOR, GUICC_565)` + `LCD_SetSizeEx(320,240)` + `Config.Orientation = GUI_SWAP_XY` |
| 底层读写 | 同文件的四个回调 | `LcdWriteReg` 写 `0x60000000`、`LcdWriteData*` 读写 `0x60020000`（FSMC NE1 + A16） |
| 控制器初始化 | `LCD_X_DisplayDriver(LCD_X_INITCONTROLLER)` | 调 `BSP_LCD_PanelInit()`：GPIO + FSMC + ILI9341 寄存器序列 + 开背光 |
| 操作系统对接 | `GUI_X_FreeRTOS.c` | `GUI_X_GetTime` 用 tick、`GUI_X_Lock/Unlock` 用互斥量（OS 版库必须有） |
| 界面代码 | `app_gui.c` | `APP_GUI_Init()` 画静态界面，`APP_GUI_UpdateEnv()` 只重画数值区 |

- `gui_task` 起来先 `GUI_Init()`（emWin 内部会依次调上表那几个函数），再画界面，之后阻塞在 `g_gui_queue`；
- `dht11_task` 每采到一组数据（成功或失败都算），用 `xQueueOverwrite` 写进 `g_gui_queue`（深度 1），`gui_task` 取最新一组画上去 —— 屏幕和串口打印的数字始终一致；
- 汉字：STemWin 库里没有中文点阵字体，所以那 13 个字（内蒙古民族大学云飞炎温度湿）还是用 `bsp_ili9341_font.h` 的 16x16 点阵，靠 `GUI_DrawPixel()` 点亮笔画；英文和数字全部走 emWin 自带字体；
- 函数名前面带 `APP_` 是为了避开 emWin 自己的 `GUI_Init()`。

## 五、FreeRTOS 配置要点（`User/FreeRTOSConfig.h`）

```c
configCPU_CLOCK_HZ      SystemCoreClock      /* 72MHz */
configTICK_RATE_HZ      1000                 /* 1 tick = 1ms */
configMAX_PRIORITIES    7
configTOTAL_HEAP_SIZE   12 * 1024            /* heap_4，够 6 个任务 */
configCHECK_FOR_STACK_OVERFLOW  2
configUSE_MUTEXES       1
configUSE_TIMERS        0
configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY  5
```

### 中断优先级（最容易翻车的一条）

用 `NVIC_PriorityGroup_4`，NVIC 的 0~15 就是抢占优先级：

| 中断 | 优先级 | 说明 |
|------|-------|------|
| PendSV / SysTick | 15 | FreeRTOS 自己配，最低 |
| USART1 | **6** | 用了 `xQueueSendFromISR`，必须 ≥ 5 |
| EXTI0（K1）/ EXTI15_10（K2） | **6** | 同样用了 `xQueueSendFromISR`，必须 ≥ 5 |

### 三个内核异常归 FreeRTOS

`FreeRTOSConfig.h` 里 `#define vPortSVCHandler SVC_Handler` 等三条，
所以 `stm32f10x_it.c` 里只保留 NMI/HardFault/MemManage/BusFault/UsageFault/DebugMon，
再写 SVC/PendSV/SysTick 就是 multiply defined。

## 六、DHT11 在 RTOS 里怎么保住时序

DHT11 靠脉宽区分 0/1（26~28µs = 0，70µs = 1），任务切换会把时序拖歪：

1. **起始信号 20ms**：`vTaskDelay(20)`，总线照样被拉低，CPU 去跑别的任务；
2. **应答 + 40bit（约 4ms）**：`vTaskSuspendAll()` 挂起调度器，读完 `xTaskResumeAll()`。挂起**不影响中断**，串口字节照样进队列；
3. **微秒时间**：`bsp_delay.c` 用空闲的 TIM2 做 1MHz 跑表（72 分频、不开中断、只读 CNT）；
4. **不需要总线锁**：全工程只有 `dht11_task` 碰这条总线，串口 `6` 只是给信号量让它去读，自己不动 IO；
5. **两次采集至少隔 1s**（DHT11 手册要求），手动触发来得太快会自己补足间隔。

## 七、文件结构

```
yone_rtos\
├── Libraries\
│   ├── CMSIS\          内核 + 启动文件（原样）
│   ├── FWlib\          标准外设库（原样）
│   ├── FreeRTOS\       FreeRTOS V10.4.3
│   │   ├── include\    FreeRTOS.h / task.h / queue.h / semphr.h ...
│   │   ├── port\       port.c / portmacro.h（RVDS ARM_CM3）
│   │   └── src\        tasks.c / queue.c / list.c / heap_4.c
│   └── STemWin\        STemWin 5.32（emWin 图形库）
│       ├── inc\        emWin 头文件（GUI.h / WM.h / DIALOG.h / GUIDRV_FlexColor.h ... 104 个）
│       ├── Config\     GUIConf.c/.h、LCDConf.h、LCDConf_FlexColor.c（本项目已改成 F103ZE + ILI9341）
│       ├── OS\         GUI_X_FreeRTOS.c（emWin ↔ FreeRTOS 的时基和互斥量）
│       ├── Lib\        STemWin532_CM3_OS_Keil.lib
│       └── Task\       野火示例（MainTask / ScreenShot / Touch_calibration，未参与编译）
├── Project\RVMDK（uv4）\iSO-STM32.uvprojx   Target: Task10_EmWinSmartBandUI
├── Output\Hex_ZH.hex   已编译，可直接下载
└── User\
    ├── main.c           初始化顺序：APP_Config_Init → BSP_* → 建任务 → 启动调度器
    ├── app_config.h/.c  任务参数、队列、信号量、全局标志
    ├── bsp_led.h/.c     七色灯：SetColor / SetIndex / Off
    ├── bsp_delay.h/.c   TIM2 1us 跑表 + vTaskDelay 毫秒延时
    ├── bsp_exti.h/.c    K1(PA0)/K2(PC13) 外部中断，中断里只丢键号进队列
    ├── bsp_beep.h/.c    蜂鸣器 On / Off
    ├── bsp_usart.h/.c   USART1 初始化、带锁发送、RXNE 中断进队列
    ├── bsp_dht11.h/.c   DHT11 读一帧，返回温湿度，不打印
    ├── bsp_ili9341_lcd.h/.c  液晶驱动：FSMC 8080 16 位、初始化、画点/矩形/字符/汉字
    ├── bsp_ili9341_font.h    字模：ASCII 8x16 + 13 个 16x16 汉字（头文件，不进 Keil 分组）
    ├── app_gui.h/.c     液晶版面：静态界面 + 数值区刷新
    ├── led_task.c       任务 1
    ├── key_task.c       任务 2
    ├── beep_task.c      任务 3
    ├── uart_task.c      任务 4
    ├── dht11_task.c     任务 5
    ├── gui_task.c       任务 6
    ├── FreeRTOSConfig.h FreeRTOS 配置
    ├── stm32f10x_it.c   只剩内核异常
    └── stm32f10x_conf.h
```

## 八、引脚

| 功能 | 引脚 | 说明 |
|------|------|------|
| LED_R / G / B | PB5 / PB0 / PB1 | 共阳极，低电平点亮 |
| 蜂鸣器 | PA8 | 高电平响 |
| K1 / K2 | PA0 / PC13 | 上拉输入，按下为低，下降沿触发 |
| DHT11 DATA | PE6 | 单总线，板上 4.7k 上拉（U16 座，传感器出厂不焊，要自己插） |
| USART1 TX / RX | PA9 / PA10 | 115200 8-N-1，经 CH340 接电脑 |
| LCD 数据 D0~D15 | PD14 PD15 PD0 PD1 PE7~PE15 PD8 PD9 PD10 | FSMC 16 位数据线 |
| LCD CS (NE1) | PD7 | FSMC 片选 Bank1 |
| LCD RS (A16) | PD11 | 写数据地址 = 0x60000000 + 0x20000 |
| LCD RD / WR | PD4 / PD5 | FSMC_NOE / FSMC_NWE |
| LCD 背光 BL | PD12 | 高电平点亮 |
| LCD 复位 | NRST | 跟板级复位走，没有单独 GPIO |
| 触摸（没用） | PE0~PE4 | TP_CS / TP_IRQ / DCLK / DOUT / DIN |

## 九、上板验证

1. Keil 打开 `Project\RVMDK（uv4）\iSO-STM32.uvprojx`，编译 0 error 0 warning，下载 `Output\Hex_ZH.hex`；
2. 串口助手 115200 8-N-1：上电看到开机说明，之后每 2s 一行温湿度；
3. 发 `1` / `3`：灯七色循环、蜂鸣器三短三长三短；发 `5`：全部停；
4. 按 K1 让屏幕亮/灭（背光切换，亮起来还是刚才那屏最新数据），按 K2 切蜂鸣器；
5. 液晶：上电 1s 内出现"内蒙古民族大学 / 云飞炎 / 温度 / 湿度"，之后数字每 2s 更新一次；
6. 一直 `no response`：检查 DHT11 有没有插在 U16 座、DATA 是不是 PE6。

## 十、可能踩的坑

| 现象 | 原因 / 处理 |
|------|------------|
| `multiply defined symbol SysTick_Handler` | `stm32f10x_it.c` 里又写了 SysTick/PendSV/SVC |
| `cannot open source input file "FreeRTOS.h"` | Include Paths 要有 `..\..\Libraries\FreeRTOS\include` 和 `..\..\Libraries\FreeRTOS\port` |
| 停在 `vApplicationMallocFailedHook` | 堆不够，调大 `configTOTAL_HEAP_SIZE` |
| 停在 `vApplicationStackOverflowHook` | 某个任务栈小，调大对应 `APP_TASK_STACK_*` |
| 按一下键，灯开关好几次 | EXTI 抖动；确认 `key_task.c` 里 20ms 消抖和 200ms 连按保护没被删 |
| 一发命令就进 HardFault | USART1 或 EXTI 中断优先级 < 5，改成 6 |
| 温湿度时好时坏 | 杜邦线太长/接触不良，或把 `dht11_task` 优先级提到 3 以上 |
| 液晶全黑 | ① 背光没开：把 `bsp_ili9341_lcd.c` 里 PD12 的 `SetBits/ResetBits` 对调试试；② 屏没插到底；③ 没把 `stm32f10x_fsmc.c` 加进 FWLB |
| 背光亮但画面全黑/全是雪花点 | RS 地址算错：把 `bsp_ili9341_lcd.h` 里 `LCD_DATA_ADDR` 从 `0x60020000` 改成 `0x60010000`（A16 按 8 位算的情形） |
| 液晶花屏 / 颜色像雪花 | FSMC 太快：把 `FSMC_DataSetupTime` 从 `0x0F` 加到 `0x1F` |
| 画面上下/左右颠倒 | emWin 走这条路：改 `LCDConf_FlexColor.c` 里 `Config.Orientation`（`GUI_SWAP_XY` 换成 `GUI_SWAP_XY|GUI_MIRROR_X` 或 `|GUI_MIRROR_Y`），和 `bsp_ili9341_lcd.c` 里 `LCD_WriteReg(0x36, 0x28)` 那个 MADCTL 保持一致 |
| 屏幕有字但没颜色（全白/全黑字） | 面板 BGR/RGB 顺序：`0x36` 的最低位（0x08）拨一下 |
| 汉字显示成方框 | 用的是 `bsp_ili9341_font.h` 里的 13 个字，其它汉字没有字模，得自己加 |
| `cannot open source input file "GUI.h"` | Include Paths 要加 `..\..\Libraries\STemWin\inc` 和 `..\..\Libraries\STemWin\Config` |
| 链接报 `GUI_X_Lock` / `GUI_X_GetTime` 未定义 | 用的是 OS 版库，必须带 `StemWin/OS\GUI_X_FreeRTOS.c`，且 `GUIConf.h` 里 `GUI_OS` 为 1 |
| 链接报 `GUI_TOUCH_X_...` 未定义 | 没接触摸屏却把 `GUI_SUPPORT_TOUCH` 开了，改回 0 |
| 跑起来停在 `GUI_X_InitOS` 的 `configASSERT` | FreeRTOS 堆不够建互斥量，调大 `configTOTAL_HEAP_SIZE` |

## 十一、想再加一个任务

在 `app_config.h` 里加参数，`main.c` 里照着写：

```c
xTaskCreate(my_task, "MY", 128, NULL, 2, NULL);   /* 名字 8 字符内、栈 128 字、优先级 2 */
```

新任务里必须有 `for(;;)` 且一定要有阻塞（`vTaskDelay` / 等队列 / 等信号量），
否则同优先级的任务会被它饿死。
