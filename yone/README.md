# 中断控制七色灯 + 蜂鸣器（STM32F103，野火指南者）

## 一、功能

| 按键 | 动作 | 现象 |
|------|------|------|
| K1（PA0） | 按一下 | RGB 灯开始七色循环（连续变化） |
| K1（PA0） | 再按一下 | 灯灭 |
| K2（PC13） | 按一下 | 蜂鸣器常鸣 |
| K2（PC13） | 再按一下 | 停止 |

上电默认：灯灭、蜂鸣器停。跑灯节拍由 TIM2 更新中断驱动，按键由外部中断（EXTI）响应。

## 二、文件拆分（灯 = led，蜂鸣器 = beep）

```
User/
├── main.c        入口：初始化 + 主循环空转
├── led.h / led.c RGB 灯驱动、七色表、跑灯状态与切色
├── beep.h / beep.c 蜂鸣器驱动、常鸣 / 停止
├── key.h / key.c 按键外部中断（K1 / K2）
├── tim.h / tim.c TIM2 节拍中断（跑灯换色）
├── stm32f10x_it.c 内核异常处理（不含外设中断，避免重复定义）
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

七色顺序：红 → 绿 → 蓝 → 黄 → 紫 → 青 → 白。

## 四、本次修掉的 Keil5 编译/链接错误

1. **`Undefined symbol Delay_ms`**：原 `main.c` 调用了 `Delay_ms(20)`，但全工程没有定义该函数。新版按键消抖改为中断内循环延时，不再依赖 `Delay_ms`。
2. **`beep.c` 宏在定义前使用**：原 `BEEP_Init()` 里调用 `BEEP_OFF()`，而 `BEEP_OFF()` 宏定义在函数后面。新版改为 `BEEP_On() / BEEP_Off()` 两个普通函数，定义在前、调用在后。
3. **按键电平模式错误**：原 `Key_Init` 用 `GPIO_Mode_IPD`（下拉），但板子按键是上拉、按下接地（低电平有效）。新版改为 `GPIO_Mode_IPU`。
4. **缺外部中断 / 定时器库文件**：原工程 FWLB 分组只加了 `misc.c / gpio.c / rcc.c`，已补注册 `stm32f10x_exti.c`、`stm32f10x_tim.c`。
5. **中断函数重复定义风险**：`EXTI0_IRQHandler`、`EXTI15_10_IRQHandler`、`TIM2_IRQHandler` 分别放在 `key.c`、`tim.c`，`stm32f10x_it.c` 里不再写这三个函数。
6. **清理了不存在的旧源文件条目**：原工程注册的 `bsp_led.c / bsp_SysTick.c / bsp_usart1.c / bsp_ds18b20.c` 在目录里已不存在，已从工程分组移除。

## 五、工程配置（已写入 .uvprojx）

- 芯片：STM32F103ZE（大容量 HD），启动文件 `startup_stm32f10x_hd.s`
- 宏定义：`STM32F10X_HD, USE_STDPERIPH_DRIVER`
- 头文件路径含 `..\..\User`，`led.h / beep.h / key.h / tim.h` 放 User 根目录即可搜到
- USER 分组源文件：`main.c、beep.c、led.c、key.c、tim.c、stm32f10x_it.c`

## 六、参数调整

- **换色节奏**：`tim.c` 中 `TIM_TimeBaseStruct.TIM_Period`，值大变慢、值小变快（当前 4000，计数频率 10kHz，约 0.4s/色）。
- **消抖时长**：`key.c` 中 `Key_Delay(10)` 的数值。

## 七、如果编译仍报错

| 报错 | 处理 |
|------|------|
| `multiply defined symbol EXTI0_IRQHandler` 等 | 检查 `stm32f10x_it.c` 是否又写了这三个中断函数，删掉那边的 |
| `cannot open source input file "led.h"` 等 | 确认 `Options → C/C++ → Include Paths` 含 `..\..\User` |
| `Undefined symbol EXTI_Init / TIM_TimeBaseInit` | 确认 `stm32f10x_exti.c`、`stm32f10x_tim.c` 已加入 FWLB 分组并编译 |
