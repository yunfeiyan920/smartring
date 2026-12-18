#include "bsp_exti.h"
#include "app_config.h"

/* 中断里发队列，所以中断优先级必须 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY(5)
 * 这里统一给 6；优先级分组是 NVIC_PriorityGroup_4，数值越大优先级越低
 */
#define BSP_KEY_PREEMPT_PRIO   6
#define BSP_KEY_SUB_PRIO       0

static void BSP_KEY_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);

    /* 按键上拉输入：不按是高电平，按下接地 */
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStruct.GPIO_Pin = BSP_KEY1_PIN;
    GPIO_Init(BSP_KEY1_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.GPIO_Pin = BSP_KEY2_PIN;
    GPIO_Init(BSP_KEY2_PORT, &GPIO_InitStruct);
}

static void BSP_KEY_EXTI_Init(void)
{
    EXTI_InitTypeDef EXTI_InitStruct;
    NVIC_InitTypeDef NVIC_InitStruct;

    /* PA0 -> EXTI0，PC13 -> EXTI13 */
    GPIO_EXTILineConfig(BSP_KEY1_PORT_SRC, BSP_KEY1_PIN_SRC);
    GPIO_EXTILineConfig(BSP_KEY2_PORT_SRC, BSP_KEY2_PIN_SRC);

    EXTI_InitStruct.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Falling;   /* 按下是下降沿 */
    EXTI_InitStruct.EXTI_LineCmd = ENABLE;

    EXTI_InitStruct.EXTI_Line = BSP_KEY1_EXTI;
    EXTI_Init(&EXTI_InitStruct);

    EXTI_InitStruct.EXTI_Line = BSP_KEY2_EXTI;
    EXTI_Init(&EXTI_InitStruct);

    NVIC_InitStruct.NVIC_IRQChannel                   = BSP_KEY1_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = BSP_KEY_PREEMPT_PRIO;
    NVIC_InitStruct.NVIC_IRQChannelSubPriority        = BSP_KEY_SUB_PRIO;
    NVIC_InitStruct.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    NVIC_InitStruct.NVIC_IRQChannel = BSP_KEY2_IRQn;
    NVIC_Init(&NVIC_InitStruct);
}

void BSP_EXTI_Init(void)
{
    BSP_KEY_GPIO_Init();
    BSP_KEY_EXTI_Init();
}

/* 把键号送进 key_task，出队后由任务做消抖和业务判断 */
static void BSP_KEY_SendEventFromISR(uint8_t key_id)
{
    BaseType_t woken = pdFALSE;

    if (g_key_event_queue != NULL)
    {
        xQueueSendFromISR(g_key_event_queue, &key_id, &woken);
    }

    portYIELD_FROM_ISR(woken);
}

/* KEY1：PA0 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(BSP_KEY1_EXTI) != RESET)
    {
        EXTI_ClearITPendingBit(BSP_KEY1_EXTI);
        BSP_KEY_SendEventFromISR(APP_KEY_ID_K1);
    }
}

/* KEY2：PC13，和 EXTI10~EXTI15 共用这个入口 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(BSP_KEY2_EXTI) != RESET)
    {
        EXTI_ClearITPendingBit(BSP_KEY2_EXTI);
        BSP_KEY_SendEventFromISR(APP_KEY_ID_K2);
    }
}
