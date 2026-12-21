/*********************************************************************
*                SEGGER Microcontroller GmbH & Co. KG                *
*        Solutions for real time microcontroller applications        *
**********************************************************************
File        : GUI_X_FreeRTOS.c
Purpose     : emWin 与 FreeRTOS 的对接层（OS 版库必须提供）
              时基、延时、互斥锁、任务 ID
----------------------------------------------------------------------
* 工程里链接的库是 STemWin532_CM3_OS_Keil.lib，
* 它内部按"多任务"编译，会引用下面这几个 GUI_X_ 函数，
* 缺一个就链接不过。
* 这里用 FreeRTOS V10 的写法（SemaphoreHandle_t），
* 原来的野火版本用的是 V9 的 xSemaphoreHandle / vSemaphoreCreateBinary。
* ------------------------------------------------------------------
*/

#include "GUI.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/*********************************************************************
*
*       全局对象
*
*       注意：emWin 的 GUI_LOCK() 会嵌套加锁（GUI_Init 内部会一层层
*       调 GUI_ 开头的函数），所以这里必须用【递归互斥量】，
*       用普通互斥量会自己把自己锁死（现象就是 GUI_Init 再也不返回）。
*/
static SemaphoreHandle_t xGuiMutex   = NULL;   /* 保护 emWin 内部（递归） */
static SemaphoreHandle_t xSemaTxDone = NULL;   /* GUI_X_WaitEvent/SignalEvent 用 */

/*********************************************************************
*
*       Timing
*/
int GUI_X_GetTime(void)
{
  return (int)xTaskGetTickCount();
}

void GUI_X_Delay(int ms)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
  {
    vTaskDelay(pdMS_TO_TICKS(ms));
  }
}

/*********************************************************************
*
*       GUI_X_Init
*/
void GUI_X_Init(void)
{
  /* 硬件在 LCD_X_DisplayDriver 里初始化，这里空着 */
}

/*********************************************************************
*
*       GUI_X_ExecIdle
*
*       WM 空闲时被调用，让出 CPU
*/
void GUI_X_ExecIdle(void)
{
  GUI_X_Delay(1);
}

/*********************************************************************
*
*       Multitasking
*/
void GUI_X_InitOS(void)
{
  if (xGuiMutex == NULL)
  {
    xGuiMutex = xSemaphoreCreateRecursiveMutex();
    configASSERT(xGuiMutex != NULL);
  }

  if (xSemaTxDone == NULL)
  {
    xSemaTxDone = xSemaphoreCreateBinary();
    configASSERT(xSemaTxDone != NULL);
  }
}

void GUI_X_Lock(void)
{
  if (xGuiMutex == NULL)
  {
    GUI_X_InitOS();
  }

  xSemaphoreTakeRecursive(xGuiMutex, portMAX_DELAY);
}

void GUI_X_Unlock(void)
{
  xSemaphoreGiveRecursive(xGuiMutex);
}

U32 GUI_X_GetTaskId(void)
{
  return (U32)xTaskGetCurrentTaskHandle();
}

void GUI_X_WaitEvent(void)
{
  /* 本工程没有触摸/按键事件源，这里绝不能死等（死等 = GUI 任务永远醒不来），
   * 睡 1 个 tick 就返回，让 emWin 的循环自己去轮询
   */
  GUI_X_Delay(1);
}

void GUI_X_SignalEvent(void)
{
  /* 没有事件源，留着空实现即可 */
}

/*********************************************************************
*
*       Logging：Release 版什么都不做
*/
void GUI_X_Log     (const char * s) { (void)s; }
void GUI_X_Warn    (const char * s) { (void)s; }
void GUI_X_ErrorOut(const char * s) { (void)s; }

/*************************** End of file ****************************/
