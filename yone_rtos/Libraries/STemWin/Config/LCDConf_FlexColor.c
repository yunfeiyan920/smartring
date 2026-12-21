/*********************************************************************
*                SEGGER Microcontroller GmbH & Co. KG                *
*        Solutions for real time microcontroller applications        *
**********************************************************************
File        : LCDConf_FlexColor.c
Purpose     : ILI9341（野火指南者 3.2 寸，320x240，8080 并口 16 位）
              的 emWin FlexColor 配置
----------------------------------------------------------------------
* 本文件要做的三件事：
*   1. LCD_X_Config()          告诉 emWin 用哪个驱动、屏幕多大、怎么转
*   2. 四个读写回调            宽/写寄存器、写/读显存，直接打 FSMC
*   3. LCD_X_DisplayDriver()   GUI_Init() 时被回调，用来初始化屏
* ------------------------------------------------------------------
* 硬件对应关系（见 bsp_ili9341_lcd.h）：
*   FSMC Bank1 NE1，16 位数据宽度
*   写命令地址 0x60000000（A16 = 0）  写数据地址 0x60020000（A16 = 1）
*   M16C0B16 = 16 位总线、1 个命令相、16 位像素
* ------------------------------------------------------------------
*/

#include "GUI.h"
#include "GUIDRV_FlexColor.h"
#include "bsp_ili9341_lcd.h"

/*********************************************************************
*
*       屏幕物理尺寸
*/
#define XSIZE_PHYS  320
#define YSIZE_PHYS  240

#ifndef   VXSIZE_PHYS
  #define VXSIZE_PHYS XSIZE_PHYS
#endif
#ifndef   VYSIZE_PHYS
  #define VYSIZE_PHYS YSIZE_PHYS
#endif

/*********************************************************************
*
*       配置检查
*/
#ifndef XSIZE_PHYS
  #error Physical X size of display is not defined!
#endif
#ifndef YSIZE_PHYS
  #error Physical Y size of display is not defined!
#endif
#ifndef GUICC_565
  #error Color conversion not defined!
#endif
#ifndef GUIDRV_FLEXCOLOR
  #error No display driver defined!
#endif

/*********************************************************************
*
*       LcdWriteReg
*
*       写命令：RS = 0
*/
static void LcdWriteReg(U16 Data)
{
  *LCD_CMD_ADDR = Data;
}

/*********************************************************************
*
*       LcdWriteData
*
*       写一个像素/参数：RS = 1
*/
static void LcdWriteData(U16 Data)
{
  *LCD_DATA_ADDR = Data;
}

/*********************************************************************
*
*       LcdWriteDataMultiple
*
*       连续写，emWin 填矩形就是走这里
*/
static void LcdWriteDataMultiple(U16 * pData, int NumItems)
{
  while (NumItems--)
  {
    *LCD_DATA_ADDR = *pData++;
  }
}

/*********************************************************************
*
*       LcdReadDataMultiple
*
*       连续读。ILI9341 读的第一个字节是无效的（dummy read），
*       由 Config.NumDummyReads 负责补，这里只管往外搬
*/
static void LcdReadDataMultiple(U16 * pData, int NumItems)
{
  while (NumItems--)
  {
    *pData++ = *LCD_DATA_ADDR;
  }
}

/*********************************************************************
*
*       LCD_X_Config
*
*       GUI_Init() 时调用，把驱动、尺寸、方向告诉 emWin
*/
void LCD_X_Config(void)
{
  GUI_DEVICE *   pDevice;
  CONFIG_FLEXCOLOR Config = {0};
  GUI_PORT_API     PortAPI = {0};

  /* 1. 选驱动 + 颜色转换：FlexColor + RGB565 */
  pDevice = GUI_DEVICE_CreateAndLink(GUIDRV_FLEXCOLOR, GUICC_565, 0, 0);

  /* 2. 尺寸 */
  LCD_SetSizeEx (0, XSIZE_PHYS , YSIZE_PHYS);
  LCD_SetVSizeEx(0, VXSIZE_PHYS, VYSIZE_PHYS);

  /* 3. 方向：屏初始化里 MADCTL = 0x28（MV + BGR），
   *    也就是行列交换成 320x240 横屏，所以这里只要 GUI_SWAP_XY。
   *    真机上如果画面上下/左右反了，在这里加 GUI_MIRROR_X 或
   *    GUI_MIRROR_Y 即可。
   */
  Config.FirstCOM       = 0;
  Config.FirstSEG       = 0;
  Config.Orientation    = GUI_SWAP_XY;
  Config.NumDummyReads  = 1;

  GUIDRV_FlexColor_Config(pDevice, &Config);

  /* 4. 挂上硬件读写函数 */
  PortAPI.pfWrite16_A0  = LcdWriteReg;
  PortAPI.pfWrite16_A1  = LcdWriteData;
  PortAPI.pfWriteM16_A1 = LcdWriteDataMultiple;
  PortAPI.pfReadM16_A1  = LcdReadDataMultiple;

  /* F66709 = ILI9341 系列；M16C0B16 = 16 位总线 / 1 命令相 / 16 位像素 */
  GUIDRV_FlexColor_SetFunc(pDevice, &PortAPI,
                           GUIDRV_FLEXCOLOR_F66709,
                           GUIDRV_FLEXCOLOR_M16C0B16);
}

/*********************************************************************
*
*       LCD_X_DisplayDriver
*
*       emWin 回调：屏的复位、初始化序列在这里做
*/
int LCD_X_DisplayDriver(unsigned LayerIndex, unsigned Cmd, void * pData)
{
  int r = -1;

  (void)LayerIndex;
  (void)pData;

  switch (Cmd)
  {
  case LCD_X_INITCONTROLLER:
    /* FSMC + GPIO + ILI9341 寄存器序列 + 开背光（不清屏，emWin 会自己清） */
    BSP_LCD_PanelInit();
    r = 0;
    break;

  default:
    r = -1;
    break;
  }

  return r;
}

/*************************** End of file ****************************/
