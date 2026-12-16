#include "usart.h"
#include "led.h"
#include "beep.h"
#include "dht11.h"
#include "systick.h"

/* 串口收到的命令表，上电和发 '?' 时打印一遍 */
static const char USART_HelpText[] =
    "---- command list ----\r\n"
    " 1 : LED on   (7-color cycle)\r\n"
    " 2 : LED off\r\n"
    " 3 : BEEP on  (SOS)\r\n"
    " 4 : BEEP off\r\n"
    " 5 : all off\r\n"
    " 6 : read DHT11 now\r\n"
    " ? : print this list\r\n"
    "----------------------\r\n";

/* ===== 接收：只保留最后一个字节 =====
 * 中断里只把字节盖到 s_rx_last 上并记时间，几微秒返回，绝不丢后面进来的字节；
 * 主循环发现线路上安静了 USART_TAIL_MS 毫秒，才把这串输入的最后一个字节
 * 回显 + 执行。所以发 "123" 只回 3，发 "345" 只回 5。
 */
static volatile uint8_t  s_rx_last    = 0;   /* 最近收到的那个字节 */
static volatile uint8_t  s_rx_pending = 0;   /* 1 = 有没处理的输入 */
static volatile uint32_t s_rx_stamp   = 0;   /* 最近收到字节的时刻（ms） */

void USART1_Init(uint32_t baud)
{
    GPIO_InitTypeDef  GPIO_InitStruct;
    USART_InitTypeDef USART_InitStruct;
    NVIC_InitTypeDef  NVIC_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9 = TX，复用推挽输出 */
    GPIO_InitStruct.GPIO_Pin   = USART1_TX_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(USART1_PORT, &GPIO_InitStruct);

    /* PA10 = RX，上拉输入（板子空闲为高，断开时也不误触发） */
    GPIO_InitStruct.GPIO_Pin  = USART1_RX_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(USART1_PORT, &GPIO_InitStruct);

    /* 115200 8-N-1，收发都开 */
    USART_InitStruct.USART_BaudRate            = baud;
    USART_InitStruct.USART_WordLength          = USART_WordLength_8b;
    USART_InitStruct.USART_StopBits            = USART_StopBits_1;
    USART_InitStruct.USART_Parity              = USART_Parity_No;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStruct.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStruct);

    /* 只开接收中断：每收到一个字节进一次 USART1_IRQHandler */
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

    /* 抢占 1，子优先级 2：高于 SysTick 时基（3/3），但不打断按键中断 */
    NVIC_InitStruct.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority  = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority         = 2;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    USART_Cmd(USART1, ENABLE);
}

/* 发送一个字节：等发送寄存器空（TXE）再写 DR */
void USART_SendByte(uint8_t ch)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }

    USART_SendData(USART1, ch);
}

/* 发字符串，遇到 '\0' 结束 */
void USART_SendString(const char *str)
{
    while (*str != '\0')
    {
        USART_SendByte((uint8_t)(*str));
        str++;
    }
}

/* 命令解析：主循环里调用，收到什么就动手做什么
 *   1 灯亮   2 灯灭   3 蜂鸣器响   4 蜂鸣器停   5 全部关闭
 *   6 立即读一次 DHT11    ? 命令表
 */
void USART_Cmd_Handler(uint8_t ch)
{
    switch (ch)
    {
        case '1':
            /* 灯亮：进入七色自动循环，并立刻显示当前颜色，不等下一个节拍 */
            g_led_run = 1;
            LED_SetColor(LED_ColorTable[g_color_idx][0],
                         LED_ColorTable[g_color_idx][1],
                         LED_ColorTable[g_color_idx][2]);
            USART_SendString(" -> LED ON\r\n");
            break;

        case '2':
            /* 灯灭：停掉自动循环，三个 IO 全拉高（共阳极熄灭） */
            g_led_run = 0;
            LED_Off();
            USART_SendString(" -> LED OFF\r\n");
            break;

        case '3':
            /* 蜂鸣器响：节奏由 SysTick 每 1ms 推进，这里只负责启动 */
            BEEP_SosStart();
            USART_SendString(" -> BEEP ON\r\n");
            break;

        case '4':
            /* 蜂鸣器停：立即拉灭，并清掉节奏进度 */
            BEEP_SosStop();
            USART_SendString(" -> BEEP OFF\r\n");
            break;

        case '5':
            /* 全部关闭：灯灭 + 蜂鸣器停，两个状态一起复位 */
            g_led_run = 0;
            LED_Off();
            BEEP_SosStop();
            USART_SendString(" -> ALL OFF\r\n");
            break;

        case '6':
            /* 立刻读一次温湿度（不等 2s 的自动周期），读完直接打印 */
            DHT11_Report();
            break;

        case '?':
            USART_SendString("\r\n");
            USART_SendString(USART_HelpText);
            break;

        default:
            /* 不认识的字符：不动作，等下一个输入 */
            break;
    }
}

/* USART1 中断服务函数：RXNE 接收中断
 *   只做一件事：把最新字节盖到 s_rx_last，记下时刻，几微秒就返回
 *   后面再来的字节会把它覆盖掉，所以一串输入最后留下的就是最后一个字节
 * 读 DR 会把 RXNE 自动清零，不用再手动 ClearITPendingBit
 */
void USART1_IRQHandler(void)
{
    uint8_t ch;

    if (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) != RESET)
    {
        ch = (uint8_t)USART_ReceiveData(USART1);

        /* 回车、换行、空格不当输入：不然勾了"发送新行"时，
         * 最后一个字节会被 \n 顶掉，看起来就"什么都不回"了
         */
        if (ch == '\r' || ch == '\n' || ch == ' ')
        {
            return;
        }

        s_rx_last    = ch;
        s_rx_stamp   = g_ms_tick;
        s_rx_pending = 1;

        return;
    }

    /* 溢出：读 SR + 读 DR 清标志，防止串口卡死 */
    if (USART_GetFlagStatus(USART1, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(USART1);
    }
}

/* 主循环里调用：线路上安静 USART_TAIL_MS 毫秒后才动手
 *   只回显、只执行这串输入的最后一个字节，前面的直接扔掉
 */
void USART_Poll(void)
{
    uint8_t ch;

    if (s_rx_pending == 0)
    {
        return;
    }

    if ((uint32_t)(g_ms_tick - s_rx_stamp) < USART_TAIL_MS)
    {
        return;                    /* 还在收，等这串发完 */
    }

    ch = s_rx_last;
    s_rx_pending = 0;

    USART_SendByte(ch);        /* 回显最后一个字节，上位机看得见下位机收到了 */
    USART_Cmd_Handler(ch);     /* 再按命令控制七色灯 / 蜂鸣器 */
}
