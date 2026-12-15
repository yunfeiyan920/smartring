# SysTick 时基 + 上位机串口控制七色灯 / 蜂鸣器（STM32F103，野火指南者）

本版在上一版（TIM2 更新中断 + 串口中断）基础上改造：

- 时基从 **TIM2 更新中断** 换成 **内核自带的 SysTick**，1ms 一次，不占用任何外设定时器；
- 串口命令改成上位机发 **1 / 2 / 3 / 4 / 5**，直接控制灯和蜂鸣器的开关；
- 已用 Keil 命令行编译通过：**0 Error(s), 0 Warning(s)**，`Output\Hex_ZH.hex` 已重新生成。

## 一、上位机命令（串口助手，115200 8-N-1）

| 上位机发送 | 下位机动作 | 串口回显 |
|-----------|-----------|---------|
| `1` | 七色灯亮：红→绿→蓝→黄→紫→青→白，每 400ms 换一色，循环 | `1 -> LED ON` |
| `2` | 七色灯灭 | `2 -> LED OFF` |
| `3` | 蜂鸣器响：SOS 节奏（三短 三长 三短）循环 | `3 -> BEEP ON` |
| `4` | 蜂鸣器停（立即静音，节奏进度清零） | `4 -> BEEP OFF` |
| `5` | 全部关闭：灯灭 + 蜂鸣器停 | `5 -> ALL OFF` |
| `?` | 打印命令表 | 命令表 |

上电串口打印：

```
==== SysTick timebase + USART1 remote control ====
Baud 115200 8-N-1.
1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF
KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help
```

上电默认：灯灭、蜂鸣器静音。勾不勾"发送新行"都可以，`\r` `\n` 空格在中断里就被丢掉。

按键功能（上一版 Task05）保留：

| 按键 | 动作 |
|------|------|
| K1（PA0） | 按一下灯亮（七色循环），再按一下灭 |
| K2（PC13） | 按一下蜂鸣器 SOS 响，再按一下停 |

## 二、SysTick 是怎么用的

SysTick 是 Cortex-M3 内核自带的 24 位递减计数器，**不属于任何外设**，所以用掉它不占用 TIM1~TIM8。

```c
SysTick->LOAD = (SystemCoreClock / 1000) - 1U;   /* 72MHz / 1000 = 72000 个计数 = 1ms */
SysTick->VAL  = 0;                               /* 清当前计数值 */
SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |     /* 时钟源 = HCLK，不分频 */
                SysTick_CTRL_TICKINT_Msk   |     /* 计到 0 触发中断 */
                SysTick_CTRL_ENABLE_Msk;         /* 启动 */
```

重装值直接由 `SystemCoreClock` 算出来，主频怎么改都不用动这段代码，时基不会像手算预分频那样有累积误差。

`SysTick_Handler`（1ms 一次）里只做三件事，都是"数数"，没有一个死等：

1. `g_ms_tick++`：全局毫秒计数，串口靠它判断"这串输入发完没有"；
2. `BEEP_Tick()`：推进 SOS 节奏（响/停多少毫秒全靠它递减）；
3. 数到 400ms 调一次 `LED_StepTick()`，切下一种颜色。

另外提供一个 `SysTick_DelayMs()`，基于 `g_ms_tick` 做阻塞延时。**只能在主循环里用**，中断里调用会因为 SysTick 优先级最低而永远等不到计数变化，直接卡死。

## 三、中断分配

| 中断 | 抢占 / 子 | 干什么 |
|------|----------|--------|
| SysTick_IRQn | 3 / 3（最低） | 1ms 时基：毫秒计数、SOS 节奏、每 400ms 换色 |
| EXTI0_IRQn | 1 / 1 | K1 切换灯亮/灭 |
| EXTI15_10_IRQn | 1 / 1 | K2 切换蜂鸣器 |
| USART1_IRQn | 1 / 2 | 收到一个字节 → 记到 `s_rx_last`，几微秒返回 |

SysTick 给最低优先级，1ms 心跳不会打断串口收字节和按键响应；反过来串口、按键可以随时打断它。

## 四、串口为什么要"只取最后一个字节"

115200 8-N-1 下一个字节只占约 87µs。如果中断里既回显又打印状态行（十几个字节，1~2ms），这期间 CPU 卡在 `while(TXE)` 上，后面的字节没人读 DR → **ORE 溢出**，硬件直接丢字节。

所以接收流程是：

1. `USART1_IRQHandler` 只做 `s_rx_last = DR; s_rx_stamp = g_ms_tick;`，几微秒返回，一个字节都不丢；
2. 主循环 `USART_Poll()` 发现距上次收到字节已超过 `USART_TAIL_MS`（50ms），判定这串输入结束；
3. 回显并执行 `s_rx_last` 这一个字节，前面的全丢掉（发 `123` 只认 `3`）。

## 五、文件结构

```
User/
├── main.c            入口：初始化 + 上电打印 + 主循环调 USART_Poll()
├── systick.h/.c      SysTick 1ms 时基（替代原来的 tim.c）、毫秒延时
├── led.h/.c          RGB 灯驱动、七色表、跑灯状态与切色
├── beep.h/.c         蜂鸣器驱动、SOS 节奏表
├── key.h/.c          按键外部中断（K1 / K2）
├── usart.h/.c        USART1 初始化、接收、回显、命令解析
├── stm32f10x_it.c    内核异常处理（不含外设中断，也没有 SysTick_Handler）
└── stm32f10x_conf.h
```

## 六、引脚（对照原理图）

| 功能 | 引脚 | 电平 / 触发 |
|------|------|------------|
| LED_R | PB5 | 共阳极，低电平点亮 |
| LED_G | PB0 | 同上 |
| LED_B | PB1 | 同上 |
| 蜂鸣器 | PA8 | 高电平响 |
| K1 | PA0 | 上拉输入，按下接地，下降沿中断 |
| K2 | PC13 | 上拉输入，按下接地，下降沿中断 |
| USART1_TX | PA9 | 复用推挽输出 |
| USART1_RX | PA10 | 上拉输入，RXNE 中断 |

七色顺序：红 → 绿 → 蓝 → 黄 → 紫 → 青 → 白。

## 七、本次改了什么

1. **新增 `User/systick.c` / `systick.h`**：SysTick 配 1ms 中断，里面放全局 `g_ms_tick`、`BEEP_Tick()`、`LED_StepTick()` 的打拍逻辑。
2. **删除 `User/tim.c` / `tim.h`**：TIM2 的 1ms 中断整段去掉，TIM2 空出来以后可以做 PWM 调光、输入捕获。
3. **`stm32f10x_it.c` 删掉空的 `SysTick_Handler`**：不改这里会和 `systick.c` 里的同名函数撞车，链接报 `multiply defined symbol SysTick_Handler`。
4. **`usart.c` 命令表重写**：1 灯亮、2 灯灭、3 蜂鸣器响、4 蜂鸣器停、5 全部关闭，`?` 打命令表；`g_ms_tick` 的来源从 `tim.h` 改成 `systick.h`。
5. **`main.c`**：`TIM2_Step_Init()` → `SysTick_Init()`，上电打印换成新命令说明。
6. **`.uvprojx`**：USER 分组里 `tim.c` 换成 `systick.c`。

## 八、参数调整

| 想改什么 | 改哪里 |
|---------|--------|
| 换色快慢 | `systick.c` 的 `LED_STEP_MS`（当前 400ms 一色） |
| SOS 节奏快慢 | `beep.h` 的 `SOS_UNIT_MS`（当前 200ms 一个单位） |
| 想要常鸣不要 SOS | `usart.c` 里把 `BEEP_SosStart()` 换成 `BEEP_On()`，`BEEP_SosStop()` 换成 `BEEP_Off()` |
| 波特率 | `usart.h` 的 `USART1_BAUD`，上位机要改成一样 |
| 输入结束判据 | `usart.h` 的 `USART_TAIL_MS`（当前 50ms，越小反应越快） |
| 消抖时长 | `key.c` 里 `Key_Delay(10)` 的数值 |

## 九、上板验证

1. Keil 打开 `Project\RVMDK（uv4）\iSO-STM32.uvprojx`，编译（0 error 0 warning），下载 `Output\Hex_ZH.hex`；
2. 串口助手选 CH340 对应的 COM 口，115200 8-N-1，打开串口应看到上电说明；
3. 发 `1` → 灯开始七色循环，回显 `1 -> LED ON`；
4. 发 `3` → 蜂鸣器滴滴滴（三短三长三短），回显 `3 -> BEEP ON`；
5. 发 `5` → 灯灭、蜂鸣器停，回显 `5 -> ALL OFF`；
6. 再单独发 `2` / `4` 分别验证灯、蜂鸣器的独立开关。
