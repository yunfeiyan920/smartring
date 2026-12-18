#include "bsp_beep.h"

void BSP_BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStruct.GPIO_Pin   = BSP_BEEP_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_BEEP_PORT, &GPIO_InitStruct);

    BSP_BEEP_Off();
}

void BSP_BEEP_On(void)
{
    GPIO_SetBits(BSP_BEEP_PORT, BSP_BEEP_PIN);
}

void BSP_BEEP_Off(void)
{
    GPIO_ResetBits(BSP_BEEP_PORT, BSP_BEEP_PIN);
}
