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

/* 毫秒延时：直接交给调度器，让 CPU 去跑别的任务 */
void BSP_DelayMs(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}
