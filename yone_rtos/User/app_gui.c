#include "app_gui.h"
#include "bsp_ili9341_lcd.h"

/* ===== 界面（320x240 横屏，裸驱，两页）=====
 *
 *   page 0 —— 数据页
 *     y=0   [============ TEMP / HUMI MONITOR 320x30 ============]
 *     y=44    温度  25.3 C
 *     y=96    湿度  45.0 %RH
 *     y=144  ------------------------------------------------
 *     y=152  UPTIME  00:01:23
 *     y=196  DHT11 OK (PE6)
 *     y=216  K1: NEXT PAGE   K2: COLOR
 *
 *   page 1 —— 信息页
 *     y=0   [=============== STUDENT INFO 320x30 ===============]
 *     y=66            内蒙古民族大学（7 个 16x16 汉字，居中）
 *     y=108                 云飞炎
 *     y=150  ------------------------------------------------
 *     y=170  Task10  FreeRTOS + LCD
 *     y=216  K1: NEXT PAGE   K2: COLOR
 *
 * 底色由 K2 循环切换：0 黑 1 蓝 2 紫 3 红，两页共用同一底色。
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

#define UI_HEAD_H         ( 30 )

static uint8_t  s_theme = 0;
static uint8_t  s_page  = 0;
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

/* 一串 16x16 汉字 */
static void UI_CNString(uint16_t x, uint16_t y, const uint8_t *idx, uint8_t num, uint16_t fc)
{
    uint8_t i;

    for (i = 0; i < num; i++)
    {
        BSP_LCD_DrawCN((uint16_t)(x + i * 16u), y, idx[i], fc, s_bg);
    }
}

/* ===== page 0：温度 / 湿度 / 开机时间 ===== */
static void UI_DrawEnvPage(const APP_Env_t *env)
{
    static const uint8_t s_wendu[2] = { LCD_CN_WEN, LCD_CN_DU };
    static const uint8_t s_shidu[2] = { LCD_CN_SHI, LCD_CN_DU };

    char  line[16];
    char *p;

    /* 标题栏 */
    BSP_LCD_FillRect(0, 0, LCD_WIDTH, UI_HEAD_H, LCD_COLOR_DARK);
    BSP_LCD_DrawString(66, 8, "TEMP / HUMI MONITOR", LCD_COLOR_WHITE, LCD_COLOR_DARK);

    UI_CNString(24, 52,  s_wendu, 2, LCD_COLOR_WHITE);
    UI_CNString(24, 104, s_shidu, 2, LCD_COLOR_WHITE);

    BSP_LCD_DrawHLine(12, 144, LCD_WIDTH - 24, LCD_COLOR_GRAY);

    UI_Str(24, 160, "UPTIME", LCD_COLOR_WHITE);
    UI_Str2(UI_UP_X, UI_UP_Y, "00:00:00", LCD_COLOR_WHITE);

    if ((env != NULL) && (env->err == 0u))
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
        UI_Str(24, UI_STATUS_Y, "DHT11 waiting...", LCD_COLOR_GRAY);
    }
}

/* ===== page 1：学校名 + 姓名 ===== */
static void UI_DrawInfoPage(void)
{
    static const uint8_t s_school[7] = {
        LCD_CN_NEI, LCD_CN_MENG, LCD_CN_GU, LCD_CN_MIN, LCD_CN_ZU, LCD_CN_DA, LCD_CN_XUE
    };
    static const uint8_t s_name[3] = { LCD_CN_YUN, LCD_CN_FEI, LCD_CN_YAN };

    /* 标题栏 */
    BSP_LCD_FillRect(0, 0, LCD_WIDTH, UI_HEAD_H, LCD_COLOR_DARK);
    BSP_LCD_DrawString(110, 8, "STUDENT INFO", LCD_COLOR_WHITE, LCD_COLOR_DARK);

    /* 内蒙古民族大学：7 字 x16 = 112，居中 (320-112)/2 = 104 */
    UI_CNString(104, 66, s_school, 7, LCD_COLOR_WHITE);

    /* 云飞炎：3 字 x16 = 48，居中 (320-48)/2 = 136 */
    UI_CNString(136, 108, s_name, 3, LCD_COLOR_YELLOW);

    BSP_LCD_DrawHLine(12, 150, LCD_WIDTH - 24, LCD_COLOR_GRAY);

    BSP_LCD_DrawString(24, 170, "Task10  FreeRTOS + LCD", LCD_COLOR_GRAY, s_bg);
}

/* ===== 整屏重画 ===== */
static void UI_DrawAll(const APP_Env_t *env)
{
    BSP_LCD_Clear(s_bg);

    if (s_page == APP_GUI_PAGE_INFO)
    {
        UI_DrawInfoPage();
    }
    else
    {
        UI_DrawEnvPage(env);
    }

    /* 底部提示两页都画 */
    UI_Str(24, UI_FOOT_Y, "K1: NEXT PAGE   K2: COLOR", 0xBDF7u);
}

void APP_GUI_Init(void)
{
    s_theme = g_ui_theme;
    s_page  = g_ui_page;
    s_bg    = UI_ThemeBg();

    UI_DrawAll(NULL);
}

/* 切页：整屏重画，数据由调用者随后补 */
void APP_GUI_SetPage(uint8_t page)
{
    if (page >= APP_GUI_PAGE_NUM)
    {
        page = 0;
    }

    s_page = page;

    UI_DrawAll(NULL);
}

/* 换底色：两页都跟着变 */
void APP_GUI_SetTheme(uint8_t theme)
{
    if (theme >= UI_THEME_NUM)
    {
        theme = 0;
    }

    s_theme = theme;
    s_bg    = UI_ThemeBg();

    UI_DrawAll(NULL);
}

/* ===== 开机时间 hh:mm:ss（只有数据页显示）===== */
void APP_GUI_UpdateUptime(uint32_t seconds)
{
    char     line[12];
    char    *p;
    uint32_t h = seconds / 3600u;
    uint32_t m = (seconds / 60u) % 60u;
    uint32_t s = seconds % 60u;

    if (s_page != APP_GUI_PAGE_ENV)
    {
        return;
    }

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

/* ===== 温湿度数值 + 状态行（只有数据页显示）===== */
void APP_GUI_UpdateEnv(const APP_Env_t *env)
{
    char  line[16];
    char *p;

    if ((env == NULL) || (s_page != APP_GUI_PAGE_ENV))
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
