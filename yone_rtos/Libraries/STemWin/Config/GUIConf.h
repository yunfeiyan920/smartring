/*********************************************************************
*                SEGGER Microcontroller GmbH & Co. KG                *
*        Solutions for real time microcontroller applications        *
**********************************************************************
File        : GUIConf.h
Purpose     : emWin 全局配置（本工程：F103ZE + FreeRTOS + ILI9341）
----------------------------------------------------------------------
*/

#ifndef GUICONF_H
#define GUICONF_H

/*********************************************************************
*
*       图层数量
*/
#define GUI_NUM_LAYERS            1

/*********************************************************************
*
*       多任务支持
*       注意：工程里用的库是 STemWin532_CM3_OS_Keil.lib（OS 版），
*       库内部已经按 GUI_OS = 1 编译，所以这里必须也是 1，
*       并且要提供 GUI_X_Lock / GUI_X_Unlock / GUI_X_InitOS 等函数
*       （由 OS\GUI_X_FreeRTOS.c 提供）
*/
#define GUI_OS                    (1)

/*********************************************************************
*
*       触摸支持
*       本工程没接触摸屏，关掉，否则链接时会缺 GUI_TOUCH_X_xxx
*/
#ifndef   GUI_SUPPORT_TOUCH
  #define GUI_SUPPORT_TOUCH       (0)
#endif

/*********************************************************************
*
*       默认字体
*/
#define GUI_DEFAULT_FONT          &GUI_Font16_ASCII

/*********************************************************************
*
*       功能包
*/
#define GUI_SUPPORT_MOUSE         (0)     /* 没有鼠标 */
#define GUI_WINSUPPORT            (1)     /* 窗口管理器 */
#define GUI_SUPPORT_MEMDEV        (1)     /* 存储设备 */
#define GUI_SUPPORT_DEVICES       (1)     /* 设备指针 */

/*********************************************************************
*
*       ARGB 颜色格式（要和库的编译选项一致）
*/
#define GUI_USE_ARGB              (1)

#endif  /* GUICONF_H */

/*************************** End of file ****************************/
