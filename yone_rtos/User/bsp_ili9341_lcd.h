#ifndef __BSP_ILI9341_LCD_H
#define __BSP_ILI9341_LCD_H

#include "stm32f10x.h"

/* ============================================================
 * 野火指南者 3.2 寸液晶（ILI9341，320x240，8080 并口）
 * 走 FSMC Bank1 NE1，16 位数据宽度：
 *   D0~D15 : PD14 PD15 PD0 PD1 PE7~PE15 PD8 PD9 PD10
 *   CS  NE1: PD7      RS A16: PD11
 *   RD NOE : PD4      WR NWE: PD5
 *   背光 BL: PD12（高电平点亮）
 *   复位    : 接板级 NRST，没有单独 GPIO
 * 注意：16 位总线时 FSMC_A16 对应 CPU 地址 bit17，
 *       所以"写数据"地址是 0x60000000 + 0x20000
 * ============================================================ */
#define LCD_CMD_ADDR    ( (volatile uint16_t *)0x60000000 )
#define LCD_DATA_ADDR   ( (volatile uint16_t *)0x60020000 )

#define LCD_WIDTH       320
#define LCD_HEIGHT      240

/* RGB565 常用颜色 */
#define LCD_COLOR_BLACK     0x0000
#define LCD_COLOR_WHITE     0xFFFF
#define LCD_COLOR_RED       0xF800
#define LCD_COLOR_GREEN     0x07E0
#define LCD_COLOR_BLUE      0x001F
#define LCD_COLOR_YELLOW    0xFFE0
#define LCD_COLOR_CYAN      0x07FF
#define LCD_COLOR_MAGENTA   0xF81F
#define LCD_COLOR_GRAY      0x8410
#define LCD_COLOR_DARK      0x18E3   /* 深灰蓝，做标题栏 */
#define LCD_COLOR_ORANGE    0xFD20

/* 初始化：FSMC + GPIO + ILI9341 寄存器序列 + 清屏。
 * 里面有 120ms 的延时，用的是 vTaskDelay，所以必须在任务里调用。
 */
void BSP_LCD_Init(void);

/* 只做硬件初始化：FSMC + GPIO + ILI9341 寄存器序列 + 开背光，不清屏。
 * emWin 走这条路（emWin 自己会清屏），由 LCD_X_DisplayDriver() 调用。
 */
void BSP_LCD_PanelInit(void);

void BSP_LCD_Clear(uint16_t color);

/* 背光开关：1 = 亮，0 = 灭（只动 PD12 一个 GPIO，不碰 FSMC，
 * 所以在别的任务里调用也不会打断正在画图的任务）
 */
void BSP_LCD_Backlight(uint8_t on);

/* 开一个矩形窗口并准备连续写像素（内部用） */
void BSP_LCD_SetWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void BSP_LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void BSP_LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color);
void BSP_LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/* 8x16 ASCII 字符 / 字符串 */
void BSP_LCD_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fc, uint16_t bc);
void BSP_LCD_DrawString(uint16_t x, uint16_t y, const char *str, uint16_t fc, uint16_t bc);

/* 放大 2 倍的 ASCII（16x32），数值看得更清楚 */
void BSP_LCD_DrawString2x(uint16_t x, uint16_t y, const char *str, uint16_t fc, uint16_t bc);

/* 16x16 汉字：cn_idx 用下面这几个下标 */
#define LCD_CN_NUM   ( 15 )
#define LCD_CN_NEI   ( 0 )    /* 内 */
#define LCD_CN_MENG  ( 1 )    /* 蒙 */
#define LCD_CN_GU    ( 2 )    /* 古 */
#define LCD_CN_MIN   ( 3 )    /* 民 */
#define LCD_CN_ZU    ( 4 )    /* 族 */
#define LCD_CN_DA    ( 5 )    /* 大 */
#define LCD_CN_XUE   ( 6 )    /* 学 */
#define LCD_CN_YUN   ( 7 )    /* 云 */
#define LCD_CN_FEI   ( 8 )    /* 飞 */
#define LCD_CN_YAN   ( 9 )    /* 炎 */
#define LCD_CN_WEN   ( 10 )   /* 温 */
#define LCD_CN_DU    ( 11 )   /* 度 */
#define LCD_CN_SHI   ( 12 )   /* 湿 */
#define LCD_CN_BU    ( 13 )   /* 步 */
#define LCD_CN_SHU   ( 14 )   /* 数 */

void BSP_LCD_DrawCN(uint16_t x, uint16_t y, uint8_t cn_idx, uint16_t fc, uint16_t bc);

/* 汉字点阵本体（16x16，每行 2 字节），定义在 bsp_ili9341_font.h 里，
 * 这里只做声明，方便 app_gui.c 用 emWin 的画点函数自己画汉字
 */
extern const unsigned char LCD_CN_16x16[LCD_CN_NUM][32];

#endif /* __BSP_ILI9341_LCD_H */
