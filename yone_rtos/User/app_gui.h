#ifndef __APP_GUI_H
#define __APP_GUI_H

#include "stm32f10x.h"
#include "app_config.h"

/* 液晶界面（320x240 横屏，裸驱 ILI9341）
 *
 * 两页，K1 翻页：
 *   page 0  数据页：温度 / 湿度 / 步数 / 开机时间 UPTIME
 *   page 1  信息页：内蒙古民族大学 / 云飞炎
 *
 *   APP_GUI_Init()         按当前页画一次整屏
 *   APP_GUI_SetPage()      切页并整屏重画（K1 用）
 *   APP_GUI_SetTheme()     换背景配色（K2 用），换完整屏重画
 *   APP_GUI_UpdateEnv()    只重画温湿度数值区（page 0 有效）
 *   APP_GUI_UpdateStep()   只重画步数（page 0 有效）
 *   APP_GUI_UpdateUptime() 只重画 hh:mm:ss（page 0 有效）
 */
#define APP_GUI_PAGE_ENV        ( 0 )   /* 温湿度 + 步数 + 开机时间 */
#define APP_GUI_PAGE_INFO       ( 1 )   /* 学校 + 姓名 */
#define APP_GUI_PAGE_NUM        ( 2 )

void APP_GUI_Init(void);
void APP_GUI_SetPage(uint8_t page);
void APP_GUI_SetTheme(uint8_t theme);
void APP_GUI_UpdateEnv(const APP_Env_t *env);
void APP_GUI_UpdateStep(uint32_t steps);
void APP_GUI_UpdateUptime(uint32_t seconds);

#endif /* __APP_GUI_H */
