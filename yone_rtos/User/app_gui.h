#ifndef __APP_GUI_H
#define __APP_GUI_H

#include "stm32f10x.h"
#include "app_config.h"

/* 液晶界面（320x240 横屏，emWin + ILI9341）
 *   APP_GUI_Init()       画一次静态界面：标题栏、学校、姓名、温湿度标签、开机时间
 *   APP_GUI_UpdateEnv()  只重画温湿度数值区
 *   APP_GUI_UpdateUptime() 只重画"开机时间 hh:mm:ss"
 *   APP_GUI_SetTheme()   换背景配色（K1 用），换完会整屏重画
 *
 * 注意：函数名前面加了 APP_，因为 emWin 自己就有 GUI_Init()。
 */
void APP_GUI_Init(void);
void APP_GUI_UpdateEnv(const APP_Env_t *env);
void APP_GUI_UpdateUptime(uint32_t seconds);
void APP_GUI_SetTheme(uint8_t theme);

#endif /* __APP_GUI_H */
