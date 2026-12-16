# SysTick 时基 + 上位机串口控制 + DHT11 温湿度显示（STM32F103，野火指南者）

在上两版（TIM2 中断版 → SysTick 版）基础上继续加功能：

- 时基用**内核自带的 SysTick**，1ms 一次，不占外设定时器；
- 上位机（串口调试助手）发 **1~5** 控制七色灯、蜂鸣器的开关，发 **6** 立刻读一次温湿度；
- 串口助手里**每 2 秒自动打印一行温湿度**：`[DHT11] Temp=25.3 C  Humi=45.0 %RH`；
- 已用 Keil 命令行编译通过：**0 Error(s), 0 Warning(s)**（Code=4960 B），`Output\Hex_ZH.hex` 已重新生成。

## 一、先说传感器：板上默认没有焊

原理图第 3 页右下角那个 **DHT11/DS18B20 接口**（U16）是"兼容座"，**出厂默认不焊传感器**：

| 座上引脚 | 接到 | 说明 |
|---------|------|------|
| VDD | 3V3 | |
| DATA | **PE6** | 板上自带 4.7k 上拉到 3V3 |
| NC | — | 空脚 |
| GND | GND | |

所以要测温湿度，你得自己把 **DHT11 模块**插到 U16 上（三针模块：VCC→VDD、DATA→DATA、GND→GND），或者飞线到 PE6。

- 只有 **DHT11 才有湿度**；如果手里是 **DS18B20**，那个座只能测温度，本程序读它也会报无响应（协议不同）。
- 不插传感器时，串口会一直打印 `[DHT11] no response: check DHT11 on PE6`，其它功能（灯、蜂鸣器）照常工作。

## 二、上位机命令（串口助手，115200 8-N-1）

| 发送 | 动作 | 串口回显 |
|------|------|---------|
| `1` | 七色灯亮：红→绿→蓝→黄→紫→青→白，每 400ms 换一色循环 | `1 -> LED ON` |
| `2` | 七色灯灭 | `2 -> LED OFF` |
| `3` | 蜂鸣器响：SOS（三短 三长 三短）循环 | `3 -> BEEP ON` |
| `4` | 蜂鸣器停 | `4 -> BEEP OFF` |
| `5` | 全部关闭（灯灭 + 蜂鸣器停） | `5 -> ALL OFF` |
| `6` | 立刻读一次温湿度 | 下面那行温湿度 |
| `?` | 打印命令表 | 命令表 |

自动打印（每 2s 一行，不用发命令）：

```
[DHT11] Temp=25.3 C  Humi=45.0 %RH
```

上电串口打印：

```
==== SysTick timebase + USART1 remote control ====
Baud 115200 8-N-1.
1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF  5:ALL OFF  6:DHT11
KEY1 toggles LED, KEY2 toggles BEEP. Send '?' for help
DHT11 temp/humi prints every 2s.
```

上电默认：灯灭、蜂鸣器静音。勾不勾"发送新行"都行，`\r` `\n` 空格在中断里就被丢掉。

按键功能保留：K1(PA0) 切换灯亮/灭，K2(PC13) 切换蜂鸣器。

## 三、DHT11 是怎么读的

单总线，一次通信 5 字节 = 40 bit：

```
湿度整数 | 湿度小数 | 温度整数 | 温度小数 | 校验和
校验和 = 前 4 字节相加的低 8 位
```

时序分三步（`dht11.c`）：

1. **主机起始信号**：PE6 配成推挽输出，拉低 **20ms**，然后释放总线（切成上拉输入），靠板上 4.7k 拉高；
2. **从机应答**：DHT11 在 20~40µs 内拉低 **80µs**，再拉高 **80µs**；
3. **40 bit 数据**：每一位都是"低 50µs + 高电平"，高电平 **26~28µs 表示 0**，**70µs 表示 1**，程序以 **45µs** 为分界线判断。

### 微秒级时间从哪来

SysTick 是 1ms 心跳，量不出 26µs 和 70µs 的区别。上一版把 TIM2 从时基里撤下来，正好空着，这里让它当"跑表"：

```c
TIM2 预分频 = 72 - 1   /* 72MHz / 72 = 1MHz，1 个计数 = 1us */
TIM2 周期   = 0xFFFF   /* 自由跑，65.5ms 回绕一次 */
```

不开 TIM2 中断，只读 `TIM2->CNT`，差值用 `(uint16_t)` 相减自动处理回绕，既准又不打断任何东西。

### 为什么放在主循环里读

一次读取要 **20ms 起始 + 约 4ms 收数据 ≈ 25ms** 的阻塞。放在主循环里、每 2 秒一次，不影响 SysTick 心跳（灯和蜂鸣器照跑）；串口字节由 RXNE 中断接管，也不会丢。

DHT11 采样间隔不能小于 1s，所以自动周期定的是 **2s**；发 `6` 手动读时最好别连按。

## 四、SysTick 是怎么用的

```c
SysTick->LOAD = (SystemCoreClock / 1000) - 1U;   /* 72MHz / 1000 = 72000 个计数 = 1ms */
SysTick->VAL  = 0;
SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |     /* 时钟源 = HCLK，不分频 */
                SysTick_CTRL_TICKINT_Msk   |     /* 计到 0 触发中断 */
                SysTick_CTRL_ENABLE_Msk;         /* 启动 */
```

重装值由 `SystemCoreClock` 算出来，主频怎么改都不用动代码，也没有预分频累积误差。

`SysTick_Handler` 里只做三件"数数"的活：`g_ms_tick++`（毫秒计数，串口判断输入结束、温湿度 2s 周期都靠它）、`BEEP_Tick()` 推进 SOS 节奏、数到 400ms 调一次 `LED_StepTick()` 切色。

## 五、中断分配

| 中断 | 抢占 / 子 | 干什么 |
|------|----------|--------|
| SysTick_IRQn | 3 / 3（最低） | 1ms 时基：毫秒计数、SOS 节奏、每 400ms 换色 |
| EXTI0_IRQn | 1 / 1 | K1 切换灯 |
| EXTI15_10_IRQn | 1 / 1 | K2 切换蜂鸣器 |
| USART1_IRQn | 1 / 2 | 收到一个字节 → 记到 `s_rx_last`，几微秒返回 |

DHT11 不占中断：纯主循环轮询 + TIM2 计数。

## 六、文件结构

```
User/
├── main.c            入口：初始化 + 上电打印 + 主循环里 DHT11_Task() / USART_Poll()
├── systick.h/.c      SysTick 1ms 时基、毫秒延时
├── dht11.h/.c        DHT11 单总线驱动、TIM2 微秒跑表、串口打印温湿度
├── led.h/.c          RGB 灯驱动、七色表、跑灯状态与切色
├── beep.h/.c         蜂鸣器驱动、SOS 节奏表
├── key.h/.c          按键外部中断（K1 / K2）
├── usart.h/.c        USART1 初始化、接收、回显、命令解析
├── stm32f10x_it.c    内核异常处理（不含外设中断，也没有 SysTick_Handler）
└── stm32f10x_conf.h
```

## 七、引脚

| 功能 | 引脚 | 电平 / 触发 |
|------|------|------------|
| LED_R | PB5 | 共阳极，低电平点亮 |
| LED_G | PB0 | 同上 |
| LED_B | PB1 | 同上 |
| 蜂鸣器 | PA8 | 高电平响 |
| K1 | PA0 | 上拉输入，按下接地，下降沿中断 |
| K2 | PC13 | 上拉输入，按下接地，下降沿中断 |
| **DHT11 DATA** | **PE6** | 单总线，板上 4.7k 上拉 |
| USART1_TX | PA9 | 复用推挽输出 |
| USART1_RX | PA10 | 上拉输入，RXNE 中断 |

七色顺序：红 → 绿 → 蓝 → 黄 → 紫 → 青 → 白。

## 八、本次改了什么

1. **新增 `User/dht11.c` / `dht11.h`**：单总线读 40 bit、校验和判断、微秒级时序、串口格式化打印（自己写的整数转字符，不引 printf）。
2. **借用 TIM2 当 1µs 跑表**：只读 `CNT`、不开中断，给 DHT11 量 26µs / 70µs 的脉宽用。
3. **`usart.c`** 加命令 `6`（立即读一次温湿度），命令表和上电说明同步更新。
4. **`main.c`** 加 `DHT11_Init()`，主循环加 `DHT11_Task()`（每 2s 自动读并打印）。
5. **`.uvprojx`** USER 分组补注册 `dht11.c`。

## 九、参数调整

| 想改什么 | 改哪里 |
|---------|--------|
| 温湿度打印周期 | `dht11.h` 的 `DHT11_PERIOD_MS`（当前 2000ms，别小于 1000） |
| 换色快慢 | `systick.c` 的 `LED_STEP_MS`（当前 400ms 一色） |
| SOS 节奏快慢 | `beep.h` 的 `SOS_UNIT_MS`（当前 200ms 一个单位） |
| 想要常鸣不要 SOS | `usart.c` 里 `BEEP_SosStart()` 换 `BEEP_On()`，`BEEP_SosStop()` 换 `BEEP_Off()` |
| 波特率 | `usart.h` 的 `USART1_BAUD`，助手要改成一样 |
| 输入结束判据 | `usart.h` 的 `USART_TAIL_MS`（当前 50ms） |

## 十、上板验证

1. Keil 打开 `Project\RVMDK（uv4）\iSO-STM32.uvprojx`，编译（0 error 0 warning），下载 `Output\Hex_ZH.hex`；
2. 串口助手选 CH340 对应的 COM 口，115200 8-N-1，打开应看到上电说明；
3. **把 DHT11 插到 U16 座**（VDD/DATA/GND 对应 3V3/PE6/GND）；
4. 等 2 秒，应看到 `[DHT11] Temp=..C  Humi=..%RH`；对着传感器哈气，湿度会明显上升；
5. 发 `1` 灯开始七色循环、`3` 蜂鸣器滴滴滴、`5` 全部停、`6` 立刻读一次温湿度；
6. 若一直 `no response`：先确认插的是 DHT11、方向没错、DATA 确实在 PE6；万用表量 DATA 对 3V3 应有 4.7k。

## 十一、常见报错

| 现象 / 报错 | 处理 |
|------------|------|
| `multiply defined symbol SysTick_Handler` | `stm32f10x_it.c` 里不能写空的 `SysTick_Handler` |
| `Undefined symbol TIM_TimeBaseInit` | 确认 FWLB 分组里有 `stm32f10x_tim.c` |
| `cannot open source input file "dht11.h"` | 确认 Include Paths 含 `..\..\User` |
| 温湿度一直 `no response` | 传感器没插 / 不是 DHT11 / DATA 没接 PE6 |
| 偶尔 `checksum error` | 时序被干扰（杜邦线太长、接触不良），换短线重插 |
| 湿度小数恒为 0 | DHT11 分辨率就是 1%RH，小数位通常为 0，属正常 |
