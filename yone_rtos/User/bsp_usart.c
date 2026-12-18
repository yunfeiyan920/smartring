#include "bsp_usart.h"
#include "app_config.h"

/* 和按键中断一样：中断里要操作队列，优先级必须 >= 5 */
#define BSP_USART_PREEMPT_PRIO   6
#define BSP_USART_SUB_PRIO       0

static void BSP_USART_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(BSP_USART_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* TX：复用推挽 */
    GPIO_InitStruct.GPIO_Pin   = BSP_USART_TX_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_USART_TX_PORT, &GPIO_InitStruct);

    /* RX：浮空输入 */
    GPIO_InitStruct.GPIO_Pin  = BSP_USART_RX_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(BSP_USART_RX_PORT, &GPIO_InitStruct);
}

static void BSP_USART_NVIC_Init(void)
{
    NVIC_InitTypeDef NVIC_InitStruct;

    NVIC_InitStruct.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = BSP_USART_PREEMPT_PRIO;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority        = BSP_USART_SUB_PRIO;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);
}

void BSP_USART_Init(uint32_t baudrate)
{
    USART_InitTypeDef USART_InitStruct;

    BSP_USART_GPIO_Init();

    RCC_APB1PeriphClockCmd(BSP_USART_CLK, ENABLE);

    USART_InitStruct.USART_BaudRate            = baudrate;
    USART_InitStruct.USART_WordLength          = USART_WordLength_8b;
    USART_InitStruct.USART_StopBits            = USART_StopBits_1;
    USART_InitStruct.USART_Parity              = USART_Parity_No;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStruct.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(BSP_USART, &USART_InitStruct);

    /* 只开接收中断：发完一个字节不用管，发送是阻塞轮询的 */
    USART_ITConfig(BSP_USART, USART_IT_RXNE, ENABLE);

    BSP_USART_NVIC_Init();

    USART_Cmd(BSP_USART, ENABLE);
}

void BSP_USART_SendString(const char *str)
{
    if (str == NULL)
    {
        return;
    }

    /* 先拿锁：dht11_task 打印温湿度时，uart_task 的回复要排队等 */
    if (g_uart_tx_mutex != NULL)
    {
        xSemaphoreTake(g_uart_tx_mutex, portMAX_DELAY);
    }

    while (*str != '\0')
    {
        while (USART_GetFlagStatus(BSP_USART, USART_FLAG_TXE) == RESET)
        {
        }
        USART_SendData(BSP_USART, (uint16_t)(*str));
        str++;
    }

    /* 等最后一个字节真正移出去再放锁 */
    while (USART_GetFlagStatus(BSP_USART, USART_FLAG_TC) == RESET)
    {
    }

    if (g_uart_tx_mutex != NULL)
    {
        xSemaphoreGive(g_uart_tx_mutex);
    }
}

/* 接收中断：一个字节进队列，别的事一概不做 */
void USART1_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    uint8_t    ch;

    if (USART_GetITStatus(BSP_USART, USART_IT_RXNE) != RESET)
    {
        ch = (uint8_t)USART_ReceiveData(BSP_USART);

        if (g_uart_rx_queue != NULL)
        {
            xQueueSendFromISR(g_uart_rx_queue, &ch, &woken);
        }
    }
    else if (USART_GetFlagStatus(BSP_USART, USART_FLAG_ORE) != RESET)
    {
        /* 溢出：读 SR 再读 DR 才能清标志，这个字节直接丢掉 */
        (void)USART_ReceiveData(BSP_USART);
    }

    portYIELD_FROM_ISR(woken);
}
