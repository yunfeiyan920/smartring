#include "stm32f10x.h"

/* ????,? SysTick_Handler ? 1ms ?? */
volatile uint32_t g_tick_ms = 0;

/* ??????(???/???),?????????? */
void Delay_ms(uint32_t ms)
{
    uint32_t i, j;
    for(i = ms; i > 0; i--)
        for(j = 7200; j > 0; j--);
}

void BEEP_Init(void);
void LED_Init(void);
void LED_Off(void);
#define BEEP_ON()   GPIO_SetBits(GPIOA, GPIO_Pin_8)
#define BEEP_OFF()  GPIO_ResetBits(GPIOA, GPIO_Pin_8)

/* ??:?PB5 ?PB0 ?PB1,????? */
static const uint16_t led_table[7] = {
    GPIO_Pin_5,
    GPIO_Pin_0,
    GPIO_Pin_1,
    GPIO_Pin_5 | GPIO_Pin_0,
    GPIO_Pin_5 | GPIO_Pin_1,
    GPIO_Pin_0 | GPIO_Pin_1,
    GPIO_Pin_5 | GPIO_Pin_0 | GPIO_Pin_1
};

void Key_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC, ENABLE);

    /* K1 = PA0,???? */
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* K2 = PC13,???? */
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_Init(GPIOC, &GPIO_InitStruct);
}

/* ?? SysTick:? 1ms ???? */
static void SysTick_Init_ms(void)
{
    SysTick_Config(SystemCoreClock / 1000);
}

int main(void)
{
    uint8_t led_on = 0;
    uint8_t beep_on = 0;
    uint8_t k1_last = 0;
    uint8_t k2_last = 0;

    /* ???? */
    uint8_t led_step = 0;
    uint32_t led_step_start = 0;

    /* SOS ???:0=?? 1=? 2=? 3=???? */
    uint8_t sos_phase = 0;
    uint8_t sos_idx = 0;          /* ?????? */
    uint32_t sos_step_start = 0;
    uint16_t sos_on_len = 0;

    BEEP_Init();
    LED_Init();
    Key_Init();
    SysTick_Init_ms();

    while(1)
    {
        uint8_t k1_now = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0);
        uint8_t k2_now = GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_13);

        /* K1 ?????:????? */
        if(k1_now == 1 && k1_last == 0)
        {
            Delay_ms(20);
            if(GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0) == 1)
            {
                led_on = !led_on;
                if(led_on)
                {
                    led_step = 0;
                    led_step_start = g_tick_ms;
                    GPIO_ResetBits(GPIOB, led_table[0]);
                }
                else
                {
                    LED_Off();
                }
            }
        }
        k1_last = k1_now;

        /* K2 ?????:?????? */
        if(k2_now == 1 && k2_last == 0)
        {
            Delay_ms(20);
            if(GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_13) == 1)
            {
                beep_on = !beep_on;
                if(beep_on)
                {
                    sos_idx = 0;
                    sos_phase = 1;          /* ???????? */
                    sos_step_start = g_tick_ms;
                    sos_on_len = 200;
                    BEEP_ON();
                }
                else
                {
                    BEEP_OFF();
                    sos_phase = 0;
                }
            }
        }
        k2_last = k2_now;

        /* ---- ????(???)---- */
        if(led_on)
        {
            if((g_tick_ms - led_step_start) >= 500)
            {
                led_step = (led_step + 1) % 7;
                led_step_start = g_tick_ms;
                LED_Off();
                GPIO_ResetBits(GPIOB, led_table[led_step]);
            }
        }

        /* ---- SOS ??(??????)---- */
        if(beep_on)
        {
            uint32_t elapsed = g_tick_ms - sos_step_start;

            if(sos_phase == 1)              /* ??? */
            {
                if(elapsed >= sos_on_len)
                {
                    BEEP_OFF();
                    sos_phase = 2;
                    sos_step_start = g_tick_ms;
                }
            }
            else if(sos_phase == 2)          /* ?????? */
            {
                if(elapsed >= 200)
                {
                    sos_idx++;
                    /* ?????????? */
                    if(sos_idx < 3)              /* ???:?? */
                    {
                        sos_on_len = 200;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                    else if(sos_idx == 3)        /* ?????,??? 400 */
                    {
                        sos_phase = 3;
                        sos_step_start = g_tick_ms;
                    }
                    else if(sos_idx < 6)         /* ???:?? */
                    {
                        sos_on_len = 600;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                    else if(sos_idx == 6)        /* ?????,??? 400 */
                    {
                        sos_phase = 3;
                        sos_step_start = g_tick_ms;
                    }
                    else if(sos_idx < 9)         /* ???:?? */
                    {
                        sos_on_len = 200;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                    else                         /* ????,???? */
                    {
                        sos_idx = 0;
                        sos_on_len = 200;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                }
            }
            else if(sos_phase == 3)          /* ???? 400ms */
            {
                if(elapsed >= 400)
                {
                    if(sos_idx == 3)            /* ???? */
                    {
                        sos_on_len = 600;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                    else                        /* ????(???) */
                    {
                        sos_on_len = 200;
                        BEEP_ON();
                        sos_phase = 1;
                        sos_step_start = g_tick_ms;
                    }
                }
            }
        }
    }
}