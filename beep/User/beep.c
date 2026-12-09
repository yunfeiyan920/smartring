#include "stm32f10x.h"

void Delay_ms(uint32_t ms)
{
	uint32_t i,j;
	for(i = ms; i > 0; i--)
		for(j = 7200; j > 0; j--);
}

void BEEP_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStruct;
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
	
	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_8;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStruct);
	
	GPIO_ResetBits(GPIOA, GPIO_Pin_8);
}

#define BEEP_ON()   GPIO_SetBits(GPIOA, GPIO_Pin_8)
#define BEEP_OFF()  GPIO_ResetBits(GPIOA, GPIO_Pin_8)

// ??:200ms
void Short_Beep(void)
{
	BEEP_ON();
	Delay_ms(200);
	BEEP_OFF();
	Delay_ms(200);
}

// ??:600ms
void Long_Beep(void)
{
	BEEP_ON();
	Delay_ms(600);
	BEEP_OFF();
	Delay_ms(200);
}

// SOS:????????
void Beep_SOS(void)
{
	// ??
	Short_Beep();
	Short_Beep();
	Short_Beep();
	Delay_ms(400);

	// ??
	Long_Beep();
	Long_Beep();
	Long_Beep();
	Delay_ms(400);

	// ??
	Short_Beep();
	Short_Beep();
	Short_Beep();
}

int main(void)
{
	BEEP_Init();
	while(1)
	{
		Beep_SOS();
		Delay_ms(3000); // ?? SOS ??,?? 3 ????
	}
}