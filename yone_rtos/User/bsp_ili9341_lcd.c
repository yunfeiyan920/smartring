#include "bsp_ili9341_lcd.h"
#include "bsp_ili9341_font.h"
#include "bsp_delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* 背光：PD12 高电平点亮 */
#define LCD_BL_PORT     GPIOD
#define LCD_BL_PIN      GPIO_Pin_12

/* ===== 底层读写：RS=0 写命令，RS=1 写数据 ===== */
static void LCD_WriteIndex(uint16_t idx)
{
    *LCD_CMD_ADDR = idx;
}

static void LCD_WriteData(uint16_t data)
{
    *LCD_DATA_ADDR = data;
}

static void LCD_WriteReg(uint16_t idx, uint16_t data)
{
    LCD_WriteIndex(idx);
    LCD_WriteData(data);
}

/* ===== GPIO：FSMC 的 16 根数据线 + 4 根控制线 ===== */
static void LCD_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE | RCC_APB2Periph_AFIO, ENABLE);

    /* PD0/1/4/5/7/8/9/10/11/14/15 全部复用推挽 */
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_0  | GPIO_Pin_1  | GPIO_Pin_4  | GPIO_Pin_5  |
                               GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                               GPIO_Pin_11 | GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* PE7~PE15 = D4~D12 */
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                               GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
                               GPIO_Pin_15;
    GPIO_Init(GPIOE, &GPIO_InitStruct);

    /* 背光单独做普通推挽输出。
     * 注意：这块 3.2 寸屏的 BL 是"低电平点亮"（实测），
     * 所以初始化阶段先输出高电平，让屏保持暗，等序列走完再点亮。
     */
    GPIO_InitStruct.GPIO_Pin  = LCD_BL_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(LCD_BL_PORT, &GPIO_InitStruct);
    GPIO_SetBits(LCD_BL_PORT, LCD_BL_PIN);        /* 先关，等屏初始化完再开 */
}

/* ===== FSMC：Bank1 NE1，SRAM 类型，16 位，8080 时序（Mode B）===== */
static void LCD_FSMC_Init(void)
{
    FSMC_NORSRAMInitTypeDef  FSMC_NORSRAMInitStruct;
    FSMC_NORSRAMTimingInitTypeDef FSMC_TimingStruct;

    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_FSMC, ENABLE);

    /* 读时序（ILI9341 没有读需求，但 FSMC 必须配） */
    FSMC_TimingStruct.FSMC_AddressSetupTime      = 0x01;
    FSMC_TimingStruct.FSMC_AddressHoldTime       = 0x00;
    FSMC_TimingStruct.FSMC_DataSetupTime         = 0x0F;   /* 给足时间，太快会花屏 */
    FSMC_TimingStruct.FSMC_BusTurnAroundDuration = 0x00;
    FSMC_TimingStruct.FSMC_CLKDivision           = 0x00;
    FSMC_TimingStruct.FSMC_DataLatency           = 0x00;
    FSMC_TimingStruct.FSMC_AccessMode            = FSMC_AccessMode_B;   /* 8080 接口用 B */

    FSMC_NORSRAMInitStruct.FSMC_Bank                  = FSMC_Bank1_NORSRAM1;
    FSMC_NORSRAMInitStruct.FSMC_DataAddressMux        = FSMC_DataAddressMux_Disable;
    FSMC_NORSRAMInitStruct.FSMC_MemoryType            = FSMC_MemoryType_SRAM;   /* 不是 NOR Flash */
    FSMC_NORSRAMInitStruct.FSMC_MemoryDataWidth       = FSMC_MemoryDataWidth_16b;
    FSMC_NORSRAMInitStruct.FSMC_BurstAccessMode       = FSMC_BurstAccessMode_Disable;
    FSMC_NORSRAMInitStruct.FSMC_WaitSignalPolarity    = FSMC_WaitSignalPolarity_Low;
    FSMC_NORSRAMInitStruct.FSMC_WrapMode              = FSMC_WrapMode_Disable;
    FSMC_NORSRAMInitStruct.FSMC_WaitSignalActive      = FSMC_WaitSignalActive_BeforeWaitState;
    FSMC_NORSRAMInitStruct.FSMC_WriteOperation        = FSMC_WriteOperation_Enable;
    FSMC_NORSRAMInitStruct.FSMC_WaitSignal            = FSMC_WaitSignal_Disable;
    FSMC_NORSRAMInitStruct.FSMC_ExtendedMode          = FSMC_ExtendedMode_Disable;
    FSMC_NORSRAMInitStruct.FSMC_WriteBurst            = FSMC_WriteBurst_Disable;
    FSMC_NORSRAMInitStruct.FSMC_ReadWriteTimingStruct = &FSMC_TimingStruct;
    FSMC_NORSRAMInitStruct.FSMC_WriteTimingStruct     = &FSMC_TimingStruct;

    FSMC_NORSRAMInit(&FSMC_NORSRAMInitStruct);
    FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

/* ===== ILI9341 初始化序列（厂家给的典型值）===== */
static void LCD_Controller_Init(void)
{
    LCD_WriteIndex(0x01);              /* software reset */
    BSP_DelayMs(120);

    LCD_WriteReg(0xCF, 0x00); LCD_WriteData(0xC1); LCD_WriteData(0x30);
    LCD_WriteReg(0xED, 0x64); LCD_WriteData(0x03); LCD_WriteData(0x12); LCD_WriteData(0x81);
    LCD_WriteReg(0xE8, 0x85); LCD_WriteData(0x00); LCD_WriteData(0x78);
    LCD_WriteReg(0xCB, 0x39); LCD_WriteData(0x2C); LCD_WriteData(0x00);
    LCD_WriteData(0x34);      LCD_WriteData(0x02);
    LCD_WriteReg(0xF7, 0x20);
    LCD_WriteReg(0xEA, 0x00); LCD_WriteData(0x00);
    LCD_WriteReg(0xC0, 0x23);          /* Power control 1 */
    LCD_WriteReg(0xC1, 0x10);          /* Power control 2 */
    LCD_WriteReg(0xC5, 0x3E); LCD_WriteData(0x28);   /* VCOM */
    LCD_WriteReg(0xC7, 0x86);          /* VCOM offset */
    LCD_WriteReg(0x36, 0x28);          /* MADCTL：MV + BGR，行列交换成 320x240 横屏 */
    LCD_WriteReg(0x3A, 0x55);          /* 16 位/像素 RGB565 */
    LCD_WriteReg(0xB1, 0x00); LCD_WriteData(0x18);   /* 帧率 79Hz */
    LCD_WriteReg(0xB6, 0x08); LCD_WriteData(0x82); LCD_WriteData(0x27);
    LCD_WriteReg(0xF2, 0x00);          /* 关 3G gamma */
    LCD_WriteReg(0x26, 0x01);          /* Gamma set */
    LCD_WriteReg(0xE0, 0x0F); LCD_WriteData(0x31); LCD_WriteData(0x2B);
    LCD_WriteData(0x0C);      LCD_WriteData(0x0E); LCD_WriteData(0x08);
    LCD_WriteData(0x4E);      LCD_WriteData(0xF1); LCD_WriteData(0x37);
    LCD_WriteData(0x07);      LCD_WriteData(0x10); LCD_WriteData(0x03);
    LCD_WriteData(0x0E);      LCD_WriteData(0x09); LCD_WriteData(0x00);
    LCD_WriteReg(0xE1, 0x00); LCD_WriteData(0x0E); LCD_WriteData(0x14);
    LCD_WriteData(0x03);      LCD_WriteData(0x11); LCD_WriteData(0x07);
    LCD_WriteData(0x31);      LCD_WriteData(0xC1); LCD_WriteData(0x48);
    LCD_WriteData(0x08);      LCD_WriteData(0x0F); LCD_WriteData(0x0C);
    LCD_WriteData(0x31);      LCD_WriteData(0x36); LCD_WriteData(0x0F);

    LCD_WriteIndex(0x11);              /* sleep out */
    BSP_DelayMs(120);
    LCD_WriteIndex(0x29);              /* display on */
    LCD_WriteIndex(0x2C);              /* memory write */
}

void BSP_LCD_PanelInit(void)
{
    LCD_GPIO_Init();
    LCD_FSMC_Init();
    LCD_Controller_Init();

    /* 屏初始化完成再开背光，避免开机白闪 */
    BSP_LCD_Backlight(1);
}

void BSP_LCD_Init(void)
{
    BSP_LCD_PanelInit();

    BSP_LCD_Clear(LCD_COLOR_BLACK);
}

void BSP_LCD_Backlight(uint8_t on)
{
    /* 这块屏 BL 实测是低电平点亮，这里取反处理：
     * 调用者只需要关心"on = 亮"，不用管电平极性。
     */
    if (on)
    {
        GPIO_ResetBits(LCD_BL_PORT, LCD_BL_PIN);      /* 低 = 亮 */
    }
    else
    {
        GPIO_SetBits(LCD_BL_PORT, LCD_BL_PIN);        /* 高 = 灭 */
    }
}

void BSP_LCD_SetWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint16_t x1 = (uint16_t)(x + w - 1);
    uint16_t y1 = (uint16_t)(y + h - 1);

    LCD_WriteIndex(0x2A);              /* 列地址 */
    LCD_WriteData((uint16_t)(x >> 8)); LCD_WriteData((uint16_t)(x & 0xFF));
    LCD_WriteData((uint16_t)(x1 >> 8)); LCD_WriteData((uint16_t)(x1 & 0xFF));

    LCD_WriteIndex(0x2B);              /* 行地址 */
    LCD_WriteData((uint16_t)(y >> 8)); LCD_WriteData((uint16_t)(y & 0xFF));
    LCD_WriteData((uint16_t)(y1 >> 8)); LCD_WriteData((uint16_t)(y1 & 0xFF));

    LCD_WriteIndex(0x2C);              /* 开始写显存 */
}

void BSP_LCD_Clear(uint16_t color)
{
    uint32_t i;
    uint32_t total = (uint32_t)LCD_WIDTH * LCD_HEIGHT;

    BSP_LCD_SetWindow(0, 0, LCD_WIDTH, LCD_HEIGHT);

    for (i = 0; i < total; i++)
    {
        LCD_WriteData(color);
    }
}

void BSP_LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t i;
    uint32_t total;

    if (w == 0 || h == 0)
    {
        return;
    }

    total = (uint32_t)w * h;
    BSP_LCD_SetWindow(x, y, w, h);

    for (i = 0; i < total; i++)
    {
        LCD_WriteData(color);
    }
}

void BSP_LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
    BSP_LCD_FillRect(x, y, w, 1, color);
}

void BSP_LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    BSP_LCD_DrawHLine(x, y, w, color);
    BSP_LCD_DrawHLine(x, (uint16_t)(y + h - 1), w, color);
    BSP_LCD_FillRect(x, y, 1, h, color);
    BSP_LCD_FillRect((uint16_t)(x + w - 1), y, 1, h, color);
}

/* 8x16 ASCII：一行一个字节，bit7 在最左 */
void BSP_LCD_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fc, uint16_t bc)
{
    uint8_t row;
    uint8_t col;
    uint8_t bits;
    uint8_t idx;

    if ((uint8_t)ch < 0x20 || (uint8_t)ch > 0x7E)
    {
        ch = ' ';
    }

    idx = (uint8_t)((uint8_t)ch - 0x20);

    BSP_LCD_SetWindow(x, y, 8, 16);

    for (row = 0; row < 16; row++)
    {
        bits = LCD_ASCII_8x16[idx][row];

        for (col = 0; col < 8; col++)
        {
            LCD_WriteData((bits & (0x80 >> col)) ? fc : bc);
        }
    }
}

void BSP_LCD_DrawString(uint16_t x, uint16_t y, const char *str, uint16_t fc, uint16_t bc)
{
    while (*str != '\0')
    {
        BSP_LCD_DrawChar(x, y, *str, fc, bc);
        x = (uint16_t)(x + 8);
        str++;
    }
}

/* 放大 2 倍：把 8x16 的一个点写成 2x2 的块，输出 16x32 */
void BSP_LCD_DrawString2x(uint16_t x, uint16_t y, const char *str, uint16_t fc, uint16_t bc)
{
    uint8_t  row;
    uint8_t  col;
    uint8_t  bits;
    uint8_t  idx;
    char     ch;

    while (*str != '\0')
    {
        ch = *str;

        if ((uint8_t)ch < 0x20 || (uint8_t)ch > 0x7E)
        {
            ch = ' ';
        }

        idx = (uint8_t)((uint8_t)ch - 0x20);

        BSP_LCD_SetWindow(x, y, 16, 32);

        for (row = 0; row < 32; row++)
        {
            bits = LCD_ASCII_8x16[idx][row >> 1];

            for (col = 0; col < 16; col++)
            {
                LCD_WriteData((bits & (0x80 >> (col >> 1))) ? fc : bc);
            }
        }

        x = (uint16_t)(x + 16);
        str++;
    }
}

/* 16x16 汉字：一行两个字节（左 8 列、右 8 列） */
void BSP_LCD_DrawCN(uint16_t x, uint16_t y, uint8_t cn_idx, uint16_t fc, uint16_t bc)
{
    uint8_t row;
    uint8_t col;
    uint16_t bits;

    if (cn_idx >= LCD_CN_NUM)
    {
        return;
    }

    BSP_LCD_SetWindow(x, y, 16, 16);

    for (row = 0; row < 16; row++)
    {
        bits = (uint16_t)((LCD_CN_16x16[cn_idx][row * 2] << 8) |
                          LCD_CN_16x16[cn_idx][row * 2 + 1]);

        for (col = 0; col < 16; col++)
        {
            LCD_WriteData((bits & (0x8000 >> col)) ? fc : bc);
        }
    }
}
