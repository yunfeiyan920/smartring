#include "bsp_led.h"

/* 七色：红、绿、蓝、黄(R+G)、紫(R+B)、青(G+B)、白(R+G+B)，0=亮 1=灭 */
static const uint8_t s_color_table[BSP_LED_COLOR_NUM][3] =
{
    {0, 1, 1},  /* 红 */
    {1, 0, 1},  /* 绿 */
    {1, 1, 0},  /* 蓝 */
    {0, 0, 1},  /* 黄 */
    {0, 1, 0},  /* 紫 */
    {1, 0, 0},  /* 青 */
    {0, 0, 0},  /* 白 */
};

void BSP_LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStruct.GPIO_Pin   = BSP_LED_R_PIN | BSP_LED_G_PIN | BSP_LED_B_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_LED_PORT, &GPIO_InitStruct);

    BSP_LED_Off();
}

void BSP_LED_Off(void)
{
    /* 共阳极：全拉高，三色熄灭 */
    GPIO_SetBits(BSP_LED_PORT, BSP_LED_R_PIN | BSP_LED_G_PIN | BSP_LED_B_PIN);
}

void BSP_LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    /* r/g/b 为 0 时拉低点亮，为 1 时拉高熄灭 */
    if (r == 0) GPIO_ResetBits(BSP_LED_PORT, BSP_LED_R_PIN);
    else        GPIO_SetBits(BSP_LED_PORT, BSP_LED_R_PIN);

    if (g == 0) GPIO_ResetBits(BSP_LED_PORT, BSP_LED_G_PIN);
    else        GPIO_SetBits(BSP_LED_PORT, BSP_LED_G_PIN);

    if (b == 0) GPIO_ResetBits(BSP_LED_PORT, BSP_LED_B_PIN);
    else        GPIO_SetBits(BSP_LED_PORT, BSP_LED_B_PIN);
}

void BSP_LED_SetIndex(uint8_t idx)
{
    if (idx >= BSP_LED_COLOR_NUM)
    {
        idx = 0;
    }

    BSP_LED_SetColor(s_color_table[idx][0],
                     s_color_table[idx][1],
                     s_color_table[idx][2]);
}

/* ===== 致命错误信号：白光快速闪烁，一直闪 =====
 * 用在所有"程序已经不该继续往下走"的地方：
 *   HardFault / 栈溢出 / 堆内存申请失败 / configASSERT / 任务创建失败
 * 用空循环延时，不依赖定时器、不依赖调度器、不依赖串口，
 * 哪怕在中断里、在调度器起来之前也能正常闪。
 */
void BSP_LED_FaultSignal(void)
{
    volatile uint32_t j;

    BSP_LED_Init();                     /* 异常可能发生在 GPIO 配置之前，先配好 */

    for (;;)
    {
        BSP_LED_SetColor(0, 0, 0);      /* 白 */
        for (j = 0; j < 1200000ul; j++) { }

        BSP_LED_Off();                  /* 灭 */
        for (j = 0; j < 1200000ul; j++) { }
    }
}
