#include "app_gui.h"
#include "bsp_ili9341_lcd.h"

/* ===== 界面（320x240 横屏，只用裸驱，不依赖 emWin 库）=====
 *
 *   y=0   [================ 标题栏 320x30 ================]
 *   y=44    温度  25.3 C     （标签 16x16 汉字，数值放大 2 倍）
 *   y=96    湿度  45.0 %RH
 *   y=144  ----------------------------------------------
 *   y=152  UPTIME  00:01:23  （时间放大 2 倍）
 *   y=196  DHT11 OK (PE6)
 *   y=216  K1: CHANGE BACKGROUND COLOR
 *
 * 底色由 K1 循环切换：0 黑 1 蓝 2 紫 3 红。
 * 所有文字的"背景色"都取当前底色，所以换底色只要整屏重画一遍即可。
 */

#define UI_THEME_NUM      ( 4 )

#define UI_TEMP_Y         ( 44 )
#define UI_HUMI_Y         ( 96 )
#define UI_VAL_X          ( 72 )
#define UI_VAL_W          ( 220 )
#define UI_VAL_H          ( 34 )

#define UI_UP_Y           ( 152 )
#define UI_UP_X           ( 96 )
#define UI_STATUS_Y       ( 196 )
#define UI_FOOT_Y         ( 216 )

static uint8_t  s_theme = 0;
static uint16_t s_bg    = LCD_COLOR_BLACK;

static uint16_t UI_ThemeBg(void)
{
    switch (s_theme)
    {
        case 1u:  return LCD_COLOR_BLUE;
        case 2u:  return (uint16_t)0x781Fu;        /* 紫 */
        case 3u:  return LCD_COLOR_RED;
        default:  return LCD_COLOR_BLACK;
    }
}

/* ---- 不用 printf 的数字拼接 ---- */
static char *UI_PutStr(char *p, const char *s)
{
    while (*s != '\0')
    {
        *p = *s;
        p++;
        s++;
    }

    return p;
}

static char *UI_PutInt(char *p, uint32_t v)
{
    char    tmp[8];
    uint8_t i = 0;

    if (v == 0u)
    {
        *p = '0';
        return p + 1;
    }

    while ((v > 0u) && (i < 8u))
    {
        tmp[i] = (char)('0' + (v % 10u));
        v /= 10u;
        i++;
    }

    while (i > 0u)
    {
        i--;
        *p = tmp[i];
        p++;
    }

    return p;
}

static char *UI_Put2(char *p, uint32_t v)
{
    *p = (char)('0' + ((v / 10u) % 10u));
    p++;
    *p = (char)('0' + (v % 10u));

    return p + 1;
}

/* 整数 + 一位小数，例如 25.3 */
static char *UI_PutNum1(char *p, int8_t int_part, uint8_t dec_part)
{
    if (int_part < 0)
    {
        *p = '-';
        p++;
        int_part = (int8_t)(-int_part);
    }

    p = UI_PutInt(p, (uint32_t)int_part);

    *p = '.';
    p++;
    p = UI_PutInt(p, (uint32_t)(dec_part % 10u));

    return p;
}

/* 带底色的短封装 */
static void UI_Str(uint16_t x, uint16_t y, const char *s, uint16_t fc)
{
    BSP_LCD_DrawString(x, y, s, fc, s_bg);
}

static void UI_Str2(uint16_t x, uint16_t y, const char *s, uint16_t fc)
{
    BSP_LCD_DrawString2x(x, y, s, fc, s_bg);
}

/* ===== 整屏重画（初始化 / 换底色都走这里）===== */
static void UI_DrawAll(void)
{
    BSP_LCD_Clear(s_bg);

    /* 标题栏 */
    BSP_LCD_FillRect(0, 0, LCD_WIDTH, 30, LCD_COLOR_DARK);
    BSP_LCD_DrawString(66, 8, "TEMP / HUMI MONITOR", LCD_COLOR_WHITE, LCD_COLOR_DARK);

    /* 标签：温度 / 湿度 */
    BSP_LCD_DrawCN(24, 52, LCD_CN_WEN, LCD_COLOR_WHITE, s_bg);
    BSP_LCD_DrawCN(40, 52, LCD_CN_DU,  LCD_COLOR_WHITE, s_bg);
    BSP_LCD_DrawCN(24, 104, LCD_CN_SHI, LCD_COLOR_WHITE, s_bg);
    BSP_LCD_DrawCN(40, 104, LCD_CN_DU,  LCD_COLOR_WHITE, s_bg);

    /* 数值占位 */
    UI_Str2(UI_VAL_X, UI_TEMP_Y, "--.- C",   LCD_COLOR_ORANGE);
    UI_Str2(UI_VAL_X, UI_HUMI_Y, "--.- %RH", LCD_COLOR_CYAN);

    /* 分割线 */
    BSP_LCD_DrawHLine(12, 144, LCD_WIDTH - 24, LCD_COLOR_GRAY);

    /* 开机时间 */
    UI_Str(24, 160, "UPTIME", LCD_COLOR_WHITE);
    UI_Str2(UI_UP_X, UI_UP_Y, "00:00:00", LCD_COLOR_WHITE);

    /* 状态行 */
    UI_Str(24, UI_STATUS_Y, "DHT11 waiting...", LCD_COLOR_GRAY);

    /* 底部提示 */
    UI_Str(24, UI_FOOT_Y, "K1: CHANGE BACKGROUND COLOR", 0xBDF7u);
}

void APP_GUI_Init(void)
{
    s_theme = g_ui_theme;
    s_bg    = UI_ThemeBg();

    UI_DrawAll();
}

/* K1 换底色：换色后整屏重画，内容由调用者随后补一遍 */
void APP_GUI_SetTheme(uint8_t theme)
{
    if (theme >= UI_THEME_NUM)
    {
        theme = 0;
    }

    s_theme = theme;
    s_bg    = UI_ThemeBg();

    UI_DrawAll();
}

/* ===== 开机时间 hh:mm:ss ===== */
void APP_GUI_UpdateUptime(uint32_t seconds)
{
    char     line[12];
    char    *p;
    uint32_t h = seconds / 3600u;
    uint32_t m = (seconds / 60u) % 60u;
    uint32_t s = seconds % 60u;

    if (h > 99u)
    {
        h = 99u;
    }

    p = line;
    p = UI_Put2(p, h);
    *p = ':';
    p++;
    p = UI_Put2(p, m);
    *p = ':';
    p++;
    p = UI_Put2(p, s);
    *p = '\0';

    BSP_LCD_FillRect(UI_UP_X, UI_UP_Y, 140, 32, s_bg);
    UI_Str2(UI_UP_X, UI_UP_Y, line, LCD_COLOR_WHITE);
}

/* ===== 温湿度数值 + 状态行 ===== */
void APP_GUI_UpdateEnv(const APP_Env_t *env)
{
    char  line[16];
    char *p;

    if (env == NULL)
    {
        return;
    }

    /* 先擦成底色，避免位数变化留残影 */
    BSP_LCD_FillRect(UI_VAL_X, UI_TEMP_Y, UI_VAL_W, UI_VAL_H, s_bg);
    BSP_LCD_FillRect(UI_VAL_X, UI_HUMI_Y, UI_VAL_W, UI_VAL_H, s_bg);
    BSP_LCD_FillRect(20, UI_STATUS_Y, LCD_WIDTH - 40, 18, s_bg);

    if (env->err == 0u)
    {
        p = line;
        p = UI_PutNum1(p, (int8_t)env->temp_int, env->temp_dec);
        p = UI_PutStr(p, " C");
        *p = '\0';
        UI_Str2(UI_VAL_X, UI_TEMP_Y, line, LCD_COLOR_ORANGE);

        p = line;
        p = UI_PutNum1(p, (int8_t)env->humi_int, env->humi_dec);
        p = UI_PutStr(p, " %RH");
        *p = '\0';
        UI_Str2(UI_VAL_X, UI_HUMI_Y, line, LCD_COLOR_CYAN);

        UI_Str(24, UI_STATUS_Y, "DHT11 OK (PE6)", LCD_COLOR_GREEN);
    }
    else
    {
        UI_Str2(UI_VAL_X, UI_TEMP_Y, "--.- C",   LCD_COLOR_ORANGE);
        UI_Str2(UI_VAL_X, UI_HUMI_Y, "--.- %RH", LCD_COLOR_CYAN);

        if (env->err == 1u)
        {
            UI_Str(24, UI_STATUS_Y, "NO DHT11 ON PE6", LCD_COLOR_RED);
        }
        else if (env->err == 2u)
        {
            UI_Str(24, UI_STATUS_Y, "DHT11 TIMEOUT", LCD_COLOR_RED);
        }
        else
        {
            UI_Str(24, UI_STATUS_Y, "DHT11 CHECKSUM ERR", LCD_COLOR_RED);
        }
    }
}
