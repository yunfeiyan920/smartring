#include "bsp_delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* ===== 为什么用 TIM2 当 1us 跑表 =====
 * FreeRTOS 的一个 tick 是 1ms，量不出 DHT11 需要的 26us / 70us；
 * TIM2 现在空着（时基已经是 FreeRTOS 的 SysTick 了），
 * 让它 72 分频成 1MHz 自由跑：1 个计数正好 1us，65.5ms 回绕一次。
 * 不开 TIM2 中断，只读 CNT，不打断任何东西。
 */
#define BSP_DELAY_TIM      TIM2
#define BSP_DELAY_TIM_CLK  RCC_APB1Periph_TIM2

void BSP_Delay_Init(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStruct;

    RCC_APB1PeriphClockCmd(BSP_DELAY_TIM_CLK, ENABLE);

    TIM_TimeBaseStruct.TIM_Prescaler     = 72 - 1;      /* 72MHz / 72 = 1MHz */
    TIM_TimeBaseStruct.TIM_Period        = 0xFFFF;      /* 自由跑，不回改初值 */
    TIM_TimeBaseStruct.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseStruct.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(BSP_DELAY_TIM, &TIM_TimeBaseStruct);
    TIM_Cmd(BSP_DELAY_TIM, ENABLE);
}

uint16_t BSP_Delay_GetUs(void)
{
    return (uint16_t)BSP_DELAY_TIM->CNT;
}

/* 微秒忙等：只适合几十微秒到几毫秒，长延时请用 BSP_DelayMs */
void BSP_DelayUs(uint16_t us)
{
    uint16_t start = BSP_Delay_GetUs();

    while ((uint16_t)(BSP_Delay_GetUs() - start) < us)
    {
    }
}

/* 毫秒延时：
 *   调度器已起来 —— 交给调度器，让 CPU 去跑别的任务；
 *   调度器还没起来（比如 main 里裸机点屏那次）—— 忙等，
 *   因为 vTaskDelay 在调度器启动前不能调用。
 */
void BSP_DelayMs(uint32_t ms)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
    else
    {
        while (ms-- > 0u)
        {
            BSP_DelayUs(1000);          /* 1ms 忙等 */
        }
    }
}

/* ===== 【诊断用】TIM2 更新中断心跳 =====
 * TIM2 已经在 1MHz 自由跑，计满 65536 次（65.5ms）溢出一次。
 * 每 8 次溢出（约 0.52 秒）翻一次绿灯 PB0。
 * 这个中断完全不碰 FreeRTOS 的任何东西，所以：
 *   绿灯在闪 = CPU 活着、NVIC 放行中断；
 *   绿灯不闪 = 全局中断被关（PRIMASK），说明有临界区卡死了。
 */
static volatile uint32_t s_tim_irq_cnt = 0;

void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(BSP_DELAY_TIM, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(BSP_DELAY_TIM, TIM_IT_Update);

        s_tim_irq_cnt++;

        if ((s_tim_irq_cnt & 0x07u) == 0u)
        {
            GPIOB->ODR ^= GPIO_Pin_0;   /* 绿灯 PB0 */
        }
    }
}

void BSP_Delay_TimIrqHeartbeatInit(void)
{
    NVIC_InitTypeDef NVIC_InitStruct;

    TIM_ClearFlag(BSP_DELAY_TIM, TIM_FLAG_Update);
    TIM_ITConfig(BSP_DELAY_TIM, TIM_IT_Update, ENABLE);

    NVIC_InitStruct.NVIC_IRQChannel                   = TIM2_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 15;   /* 最低，绝不干扰 RTOS */
    NVIC_InitStruct.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);
}
