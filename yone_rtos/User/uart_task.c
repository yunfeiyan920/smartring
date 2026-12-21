#include "app_config.h"
#include "bsp_usart.h"
#include "bsp_led.h"
#include "bsp_beep.h"

/* 命令表：上电和发 '?' 时打印一遍 */
static const char s_help_text[] =
    "---- command list ----\r\n"
    " 1 : LED on   (7-color cycle)\r\n"
    " 2 : LED off\r\n"
    " 3 : BEEP on  (SOS)\r\n"
    " 4 : BEEP off\r\n"
    " 5 : all off\r\n"
    " 6 : read DHT11 now\r\n"
    " 7 : step counter clear\r\n"
    " 8 : read step counter\r\n"
    " ? : print this list\r\n"
    "----------------------\r\n";

/* 拼字符串用的小工具（这里不用 printf，省 Flash 也省栈） */
static char *UART_PutStr(char *p, const char *s)
{
    while (*s != '\0')
    {
        *p = *s;
        p++;
        s++;
    }

    return p;
}

static char *UART_PutU32(char *p, uint32_t v)
{
    char    tmp[10];
    uint8_t i = 0;

    if (v == 0u)
    {
        *p = '0';
        return p + 1;
    }

    while ((v > 0u) && (i < 10u))
    {
        tmp[i] = (char)('0' + (v % 10u));
        v /= 10u;
        i++;
    }

    while (i > 0u)
    {
        i--;
        *p = tmp[i];
        p++;
    }

    return p;
}

/* 回一行：把"收到的字符 + 说明"拼成一条再发，
 * 中间不会给别的任务插一行字的机会（发送本身还有锁）
 */
static void UART_Reply(uint8_t cmd, const char *text)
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

    BSP_USART_SendString(line);
}

/* 命令解析：只改标志 / 给信号量，具体动作交给对应的任务
 *   1 灯亮循环  2 灯灭  3 蜂鸣器响  4 蜂鸣器停  5 全部关闭
 *   6 立即采一次温湿度  7 步数清零  8 读步数  ? 命令表
 */
static void UART_CmdHandler(uint8_t ch)
{
    switch (ch)
    {
        case APP_CMD_LED_ON:
            g_led_run = 1;
            BSP_LED_SetIndex(g_color_idx);   /* 先把当前颜色点亮，下一拍再换色 */
            UART_Reply(ch, " -> LED ON");
            break;

        case APP_CMD_LED_OFF:
            g_led_run = 0;
            BSP_LED_Off();
            UART_Reply(ch, " -> LED OFF");
            break;

        case APP_CMD_BEEP_ON:
            g_beep_on = 1;                   /* beep_task 下一拍就开始播 SOS */
            UART_Reply(ch, " -> BEEP ON");
            break;

        case APP_CMD_BEEP_OFF:
            g_beep_on = 0;
            BSP_BEEP_Off();                  /* 先拉灭，不等任务调度 */
            UART_Reply(ch, " -> BEEP OFF");
            break;

        case APP_CMD_ALL_OFF:
            g_led_run = 0;
            g_beep_on = 0;
            BSP_LED_Off();
            BSP_BEEP_Off();
            UART_Reply(ch, " -> ALL OFF");
            break;

        case APP_CMD_DHT11_READ:
            UART_Reply(ch, " -> read DHT11 now");
            (void)xSemaphoreGive(g_dht11_read_sem);   /* 叫醒 dht11_task 插一次采集 */
            break;

        case APP_CMD_STEP_CLEAR:
            g_step_count = 0;                        /* 步数清零，屏上下一拍就变 0 */
            UART_Reply(ch, " -> STEP CLEARED");
            break;

        case APP_CMD_STEP_PRINT:
        {
            char  line[32];
            char *p = line;

            p = UART_PutStr(p, " -> STEPS = ");
            p = UART_PutU32(p, g_step_count);
            *p = '\0';
            UART_Reply(ch, line);
            break;
        }

        case APP_CMD_HELP:
            BSP_USART_SendString("\r\n");
            BSP_USART_SendString(s_help_text);
            break;

        default:
            UART_Reply(ch, "");              /* 不认识的字符：只回显 */
            break;
    }
}

/* ===== 任务 4：串口命令 =====
 * 平时阻塞在 xQueueReceive 上，一个节拍都不占 CPU；
 * 队列里有字节才被唤醒，取出来解析、执行、回显。
 */
void uart_task(void *pvParameters)
{
    uint8_t ch;

    (void)pvParameters;

    BSP_USART_SendString("\r\n=== Task09 FreeRTOS multi-task ===\r\n");
    BSP_USART_SendString(s_help_text);

    for (;;)
    {
        if (xQueueReceive(g_uart_rx_queue, &ch, portMAX_DELAY) == pdPASS)
        {
            /* 串口助手里敲完回车会多送 \r\n，空格也不算命令 */
            if (ch == '\r' || ch == '\n' || ch == ' ')
            {
                continue;
            }

            UART_CmdHandler(ch);
        }
    }
}
