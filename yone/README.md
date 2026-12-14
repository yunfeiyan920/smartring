# 中断控制七色灯 + 蜂鸣器（STM32F103，野火指南者）

## 一、功能

### Task05：按键中断（保留）

| 按键 | 动作 | 现象 |
|------|------|------|
| K1（PA0） | 按一下 | RGB 灯开始七色循环（连续变化） |
| K1（PA0） | 再按一下 | 灯灭 |
| K2（PC13） | 按一下 | 蜂鸣器循环播 SOS（三短 三长 三短） |
| K2（PC13） | 再按一下 | 停止 |

### Task06：串口接收中断（本次新增）

串口 1（PA9/PA10，板载 CH340，115200 8-N-1）。**一串输入只认最后一个字节**：

- `USART1_IRQHandler` 只把最新字节盖到 `s_rx_last`，记下时刻，几微秒返回（不丢字节，也不回话）；
- 主循环 `USART_Poll()` 发现线路上安静 `USART_TAIL_MS`（50ms）没有新字节，才认为这串输入结束，
  只回显、只执行最后一个字节。

| 输入 | 现象 |
|------|------|
| `123` | 只回 `3`，灯变蓝 |
| `345` | 只回 `5`，灯变青 |
| `A` | 回 `A`，七色自动循环开/关 |
| `B` | 回 `B`，蜂鸣器 SOS 开/停 |

| 串口发送 | 动作 |
|----------|------|
| `1`~`7` | 固定点亮 红 / 绿 / 蓝 / 黄 / 紫 / 青 / 白（自动循环自动关闭） |
| `0` | 灯灭 |
| `A` | 七色自动循环 开 / 关（与 K1 同一套逻辑） |
| `B` | 蜂鸣器 SOS 播放 / 停止（与 K2 同一套逻辑） |
| `?` | 打印命令表（唯一会额外输出文字的字符） |

上电串口会打印：

```
==== Task06 USART1 RXNE interrupt echo ====
Baud 115200 8-N-1. Type a char, MCU echoes it back.
KEY1 toggles LED, KEY2 toggles BEEP (task5 kept).
Commands: 1-7 color, 0 off, A auto, B buzzer, ? help
```

上电默认：灯灭、蜂鸣器停。跑灯节拍由 TIM2 更新中断驱动，按键由外部中断（EXTI）响应，
串口接收由 USART1 的 RXNE 接收中断响应，回显和命令执行在主循环里做。

## 二、文件拆分（灯 = led，蜂鸣器 = beep，串口 = usart）

```
User/
├── main.c          入口：初始化 + 上电打印 + 主循环里调 USART_Poll()
├── led.h / led.c   RGB 灯驱动、七色表、跑灯状态与切色
├── beep.h / beep.c 蜂鸣器驱动、SOS 节奏表
├── key.h / key.c   按键外部中断（K1 / K2）
├── tim.h / tim.c   TIM2 1ms 节拍中断（跑灯换色 + 蜂鸣器节奏）
├── usart.h / usart.c USART1 初始化、环形缓冲、回显、命令解析
├── stm32f10x_it.c  内核异常处理（不含外设中断，避免重复定义）
└── stm32f10x_conf.h
```

## 三、引脚（对照原理图）

| 功能 | 引脚 | 电平 / 触发 |
|------|------|------|
| LED_R | PB5 | 共阳极，低电平点亮 |
| LED_G | PB0 | 同上 |
| LED_B | PB1 | 同上 |
| 蜂鸣器 | PA8 | 高电平响 |
| K1 | PA0 | 上拉输入，按下接地，下降沿中断 |
| K2 | PC13 | 上拉输入，按下接地，下降沿中断 |
| USART1_TX | PA9 | 复用推挽输出 |
| USART1_RX | PA10 | 上拉输入，RXNE 中断 |

七色顺序：红 → 绿 → 蓝 → 黄 → 紫 → 青 → 白。

## 四、中断分配

| 中断 | 抢占 / 子优先级 | 干什么 |
|------|----------------|--------|
| TIM2_IRQn | 1 / 0 | 1ms 时基：推进 SOS 节奏、每 400ms 切一色 |
| EXTI0_IRQn | 1 / 1 | K1 切换跑灯 |
| EXTI15_10_IRQn | 1 / 1 | K2 切换蜂鸣器 SOS |
| USART1_IRQn | 1 / 2 | 收到字节 → 只更新"最后一个字节"，立即返回 |

同抢占级不互相打断，USART 不会破坏 1ms 节拍。

## 五、本次修改点

1. 新增 `User/usart.c`、`User/usart.h`：USART1 初始化（PA9/PA10、115200 8-N-1）、
   发送函数、命令解析、`USART1_IRQHandler`。
2. `main.c` 增加 `USART1_Init(USART1_BAUD)` 和上电说明打印（放在最后初始化），
   主循环里加 `USART_Poll()`。
3. 工程里补注册 `stm32f10x_usart.c`（FWLB 分组）和 `usart.c`（USER 分组）。
4. 中断服务函数只在一个地方定义：`USART1_IRQHandler` 在 `usart.c`，
   `EXTI0/EXTI15_10` 在 `key.c`，`TIM2` 在 `tim.c`，`stm32f10x_it.c` 里不再写它们。
5. 接收逻辑改成"只保留最后一个字节"：中断里用 `s_rx_last` 覆盖写入，主循环等线路
   安静 `USART_TAIL_MS` 后再回显和执行，回显只出最后一个字节，命令也只执行它一个。
6. `tim.c` 增加全局 `g_ms_tick`（1ms 计数），给串口的"输入是否结束"判断当时间基准。
7. 除 `?` 之外，命令执行后不再打印"-> LED: XXX"之类的状态行，串口上只有最后一个字节。

## 六、工程配置（已写入 .uvprojx）

- 芯片：STM32F103ZE（大容量 HD），启动文件 `startup_stm32f10x_hd.s`
- 宏定义：`STM32F10X_HD, USE_STDPERIPH_DRIVER`
- 头文件路径含 `..\..\User`
- USER 分组：`main.c、beep.c、led.c、key.c、tim.c、usart.c、stm32f10x_it.c`
- FWLB 分组：`misc.c、stm32f10x_gpio.c、stm32f10x_rcc.c、stm32f10x_exti.c、stm32f10x_tim.c、stm32f10x_usart.c`

## 七、为什么要"只取最后一个"

115200、8-N-1 下一个字节只占约 87µs，调试助手把 `123` 几乎一口气打进接收端。
如果中断里既回显又打印状态行（十几个字节，1~2ms），这期间 CPU 卡在 `while(TXE)` 上，
后面的字节没人读 DR → **ORE 溢出**，硬件直接丢字节。老师那版"只回一个"、之前那版
"回 1 和 2"，本质都是这个溢出。

现在的做法是"不抢时间、只要最后结果"：

1. 中断里只做 `s_rx_last = DR; s_rx_stamp = g_ms_tick;`，几微秒返回，一个字节都不丢；
2. 主循环发现距离上一次收到字节已超过 `USART_TAIL_MS`（50ms），判定这串输入结束；
3. 回显并执行 `s_rx_last` 这一个字节，前面的全丢掉。

回车、换行、空格在中断里就被跳过，避免勾了"发送新行"时最后一个字节被 `\n` 顶掉。

## 八、参数调整

- **换色节奏**：`tim.c` 中 `LED_STEP_MS`（当前 400ms 一色）。
- **SOS 速度**：`beep.h` 中 `SOS_UNIT_MS`（当前 200ms 一个单位）。
- **波特率**：`usart.h` 中 `USART1_BAUD`（当前 115200），调试助手要设成一样。
- **输入结束判据**：`usart.h` 中 `USART_TAIL_MS`（当前 50ms，越小反应越快，太小时
  手打两个字符会被当成两次输入）。
- **消抖时长**：`key.c` 中 `Key_Delay(10)` 的数值。

## 九、如果编译仍报错

| 报错 | 处理 |
|------|------|
| `multiply defined symbol USART1_IRQHandler` | 确认 `stm32f10x_it.c` 里没再写这个函数 |
| `cannot open source input file "usart.h"` | 确认 `Options → C/C++ → Include Paths` 含 `..\..\User` |
| `Undefined symbol USART_Init / USART_Cmd` | 确认 `stm32f10x_usart.c` 已加入 FWLB 分组并编译 |
| 串口助手收不到上电说明 | 波特率 / COM 口对不上，或 PA9、PA10 没接到 CH340 |
