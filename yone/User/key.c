#include "key.h"
#include "led.h"
#include "beep.h"

/* 中断内不占用 SysTick，用简单循环做短时消抖（粗延时，约毫秒级） */
static void Key_Delay(volatile uint32_t ms)
{
    volatile uint32_t i, j;
    for (i = 0; i < ms; i++)
        for (j = 0; j < 2000; j++);
}

void Key_EXTI_Init(void)
{
    GPIO_InitTypeDef  GPIO_InitStruct;
    EXTI_InitTypeDef  EXTI_InitStruct;
    NVIC_InitTypeDef  NVIC_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                            RCC_APB2Periph_GPIOC |
                            RCC_APB2Periph_AFIO, ENABLE);

    /* ---- KEY1：PA0，上拉输入，下降沿中断 ---- */
    GPIO_InitStruct.GPIO_Pin  = GPIO_Pin_0;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource0);

    EXTI_InitStruct.EXTI_Line    = EXTI_Line0;
    EXTI_InitStruct.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStruct.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStruct);

    NVIC_InitStruct.NVIC_IRQChannel                   = EXTI0_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority  = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority         = 1;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    /* ---- KEY2：PC13，上拉输入，下降沿中断 ---- */
    GPIO_InitStruct.GPIO_Pin  = GPIO_Pin_13;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_EXTILineConfig(GPIO_PortSourceGPIOC, GPIO_PinSource13);

    EXTI_InitStruct.EXTI_Line    = EXTI_Line13;
    EXTI_InitStruct.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStruct.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStruct);

    NVIC_InitStruct.NVIC_IRQChannel                   = EXTI15_10_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority  = 1;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority         = 1;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);
}

/* K1(PA0)：切换 跑灯 / 灭灯 */
void EXTI0_IRQHandler(void)
{
    Key_Delay(10);  /* 消抖 */
    if (EXTI_GetITStatus(EXTI_Line0) != RESET)
    {
        g_led_run = !g_led_run;

        if (g_led_run == 0)
        {
            LED_Off();  /* 再按一下：灯灭 */
        }
        else
        {
            /* 重新开启跑灯：立即显示当前颜色，不等下一节拍 */
            LED_SetColor(LED_ColorTable[g_color_idx][0],
                         LED_ColorTable[g_color_idx][1],
                         LED_ColorTable[g_color_idx][2]);
        }

        EXTI_ClearITPendingBit(EXTI_Line0);
    }
}

/* K2(PC13)：切换 蜂鸣器 SOS（三短 三长 三短）播放 / 停止
 * 播放由 SysTick 的 1ms 节拍推进，中断里只负责开和停，不阻塞
 */
void EXTI15_10_IRQHandler(void)
{
    Key_Delay(10);  /* 消抖 */
    if (EXTI_GetITStatus(EXTI_Line13) != RESET)
    {
        if (g_beep_on)
        {
            BEEP_SosStop();      /* 正在播 -> 立即停 */
        }
        else
        {
            BEEP_SosStart();     /* 没播 -> 从第一声开始 */
        }

        EXTI_ClearITPendingBit(EXTI_Line13);
    }
}
