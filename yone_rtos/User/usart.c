#include "usart.h"
#include "led.h"
#include "beep.h"
#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/* 串口命令表，上电和发 '?' 时打印一遍 */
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

/* 接收队列：中断 -> 任务 的通道 */
static QueueHandle_t s_rx_queue = NULL;

/* 发送互斥锁：串口任务和温湿度任务都要打印，
 * 上一次全部发完再让下一个任务发，否则两行字会互相插进去
 */
static SemaphoreHandle_t s_tx_mutex = NULL;

void USART1_Init(uint32_t baud)
{
    GPIO_InitTypeDef  GPIO_InitStruct;
    USART_InitTypeDef USART_InitStruct;
    NVIC_InitTypeDef  NVIC_InitStruct;

    /* 先把队列和互斥锁建好，再开接收中断，避免中断先来没地方放 */
    s_rx_queue = xQueueCreate(USART_RX_QUEUE_LEN, sizeof(uint8_t));
    s_tx_mutex = xSemaphoreCreateMutex();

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

    /* 抢占优先级 6、子优先级 0（本工程用 NVIC_PriorityGroup_4，4 位全是抢占）
     * FreeRTOS 规定：调用 xxxFromISR 的中断，优先级数值必须 >= 5，
     * 否则会打断内核临界区，导致队列/调度器数据错乱，所以这里给 6。
     */
    NVIC_InitStruct.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority  = 6;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority         = 0;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    USART_Cmd(USART1, ENABLE);
}

/* 真正写 DR 的地方，不加锁（给下面两个带锁的函数内部用） */
static void USART_PutByte(uint8_t ch)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }

    USART_SendData(USART1, ch);
}

void USART_SendByte(uint8_t ch)
{
    if (s_tx_mutex != NULL)
    {
        (void)xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    }

    USART_PutByte(ch);

    if (s_tx_mutex != NULL)
    {
        (void)xSemaphoreGive(s_tx_mutex);
    }
}

void USART_SendString(const char *str)
{
    if (s_tx_mutex != NULL)
    {
        (void)xSemaphoreTake(s_tx_mutex, portMAX_DELAY);
    }

    while (*str != '\0')
    {
        USART_PutByte((uint8_t)(*str));
        str++;
    }

    if (s_tx_mutex != NULL)
    {
        (void)xSemaphoreGive(s_tx_mutex);
    }
}

/* 回一行：把"收到的字符 + 说明"拼成一条再发出去，
 * 不给别的任务在这中间插一行字的机会
 */
static void USART_Reply(uint8_t cmd, const char *text)
{
    char  line[40];
    char *p = line;

    *p = (char)cmd;
    p++;

    while (*text != '\0' && p < (line + sizeof(line) - 2))
    {
        *p = *text;
        p++;
        text++;
    }

    *p = '\r';
    p++;
    *p = '\n';
    p++;
    *p = '\0';

    USART_SendString(line);
}

/* 命令解析（在 USART_Task 里跑，不在中断里）
 *   1 灯亮   2 灯灭   3 蜂鸣器响   4 蜂鸣器停   5 全部关闭
 *   6 立即读一次 DHT11    ? 命令表
 */
void USART_Cmd_Handler(uint8_t ch)
{
    switch (ch)
    {
        case '1':
            g_led_run = 1;
            LED_SetColor(LED_ColorTable[g_color_idx][0],
                         LED_ColorTable[g_color_idx][1],
                         LED_ColorTable[g_color_idx][2]);
            USART_Reply(ch, " -> LED ON");
            break;

        case '2':
            g_led_run = 0;
            LED_Off();
            USART_Reply(ch, " -> LED OFF");
            break;

        case '3':
            BEEP_SosStart();
            USART_Reply(ch, " -> BEEP ON");
            break;

        case '4':
            BEEP_SosStop();
            USART_Reply(ch, " -> BEEP OFF");
            break;

        case '5':
            g_led_run = 0;
            LED_Off();
            BEEP_SosStop();
            USART_Reply(ch, " -> ALL OFF");
            break;

        case '6':
            USART_SendString("\r\n");
            DHT11_Report();          /* 自己会打印温湿度那一行 */
            break;

        case '?':
            USART_SendString("\r\n");
            USART_SendString(USART_HelpText);
            break;

        default:
            USART_Reply(ch, "");     /* 不认识的字符：只回显 */
            break;
    }
}

/* USART1 接收中断：只做一件事 —— 把字节丢进队列
 *   读 DR 会清 RXNE，不用手动 ClearITPendingBit；
 *   xQueueSendFromISR 成功后如果唤醒了更高优先级任务，退出中断时立刻切换。
 */
void USART1_IRQHandler(void)
{
    uint8_t   ch;
    BaseType_t woken = pdFALSE;

    if (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) != RESET)
    {
        ch = (uint8_t)USART_ReceiveData(USART1);

        /* 回车、换行、空格不算命令，丢掉就行 */
        if (ch != '\r' && ch != '\n' && ch != ' ')
        {
            (void)xQueueSendFromISR(s_rx_queue, &ch, &woken);
        }

        portYIELD_FROM_ISR(woken);
        return;
    }

    /* 溢出：读 SR + 读 DR 清标志，防止串口卡死 */
    if (USART_GetFlagStatus(USART1, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(USART1);
    }
}

/* ===== 任务 4：串口命令 =====
 * 平时阻塞在 xQueueReceive 上，一个节拍都不占；
 * 队列里有字节才被唤醒，取出来解析、执行、回显。
 */
void USART_Task(void *pvParameters)
{
    uint8_t ch;

    (void)pvParameters;

    for (;;)
    {
        if (xQueueReceive(s_rx_queue, &ch, portMAX_DELAY) == pdPASS)
        {
            USART_Cmd_Handler(ch);
        }
    }
}
