#include "stm32f10x.h"

void Delay_ms(uint32_t ms)
{
    uint32_t i,j;
    for(i = ms; i > 0; i--)
        for(j = 7200; j > 0; j--);
}

void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStruct);

    // ????(???)
    GPIO_SetBits(GPIOB, GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1);
}

// ????
void LED_Off(void)
{
    GPIO_SetBits(GPIOB, GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1);
}

int main(void)
{
    LED_Init();

    while(1)
    {
        // 1. ?
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_5);
        Delay_ms(500);

        // 2. ?
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_0);
        Delay_ms(500);

        // 3. ?
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_1);
        Delay_ms(500);

        // 4. ?(?+?)
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_5 | GPIO_Pin_0);
        Delay_ms(500);

        // 5. ?(?+?)
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_5 | GPIO_Pin_1);
        Delay_ms(500);

        // 6. ?(?+?)
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_0 | GPIO_Pin_1);
        Delay_ms(500);

        // 7. ?(?+?+?)
        LED_Off();
        GPIO_ResetBits(GPIOB, GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1);
        Delay_ms(500);
    }
}