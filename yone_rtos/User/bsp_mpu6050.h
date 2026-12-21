#ifndef __BSP_MPU6050_H
#define __BSP_MPU6050_H

#include "stm32f10x.h"

/* ============================================================
 * MPU6050 六轴传感器（本项目只用加速度，用来做计步）
 *
 * 走"软件模拟 I2C"，不占用硬件 I2C 外设，两根线随便挪：
 *      SCL = PB6      SDA = PB7
 * 这两根线正好是野火指南者板载 AT24C02（EEPROM）的 I2C1 引脚，
 * MPU6050 模块挂在上面完全没问题：EEPROM 地址 0x50，MPU6050 地址 0x68，
 * 不会打架；板上已有的 4.7k 上拉正好给总线用。
 *
 * 如果你接的是别的引脚，只改下面 6 行 + 时钟那一行。
 * ============================================================ */
#define BSP_MPU_SCL_PORT    GPIOB
#define BSP_MPU_SCL_PIN     GPIO_Pin_6
#define BSP_MPU_SDA_PORT    GPIOB
#define BSP_MPU_SDA_PIN     GPIO_Pin_7
#define BSP_MPU_GPIO_CLK    RCC_APB2Periph_GPIOB

/* 返回值 */
#define BSP_MPU_OK          ( 0 )
#define BSP_MPU_ERR_ID      ( 1 )   /* WHO_AM_I 读不到 0x68：没接线 / 接错 / 没供电 */
#define BSP_MPU_ERR_I2C     ( 2 )   /* 写寄存器没应答 */

/* 初始化 GPIO（只配引脚，不去碰传感器，上电调用一次即可） */
void     BSP_MPU6050_Init(void);

/* 探测 + 配置：读 WHO_AM_I，对了再写配置寄存器。
 * 返回 BSP_MPU_OK 表示传感器在线且已经配置好，可以开始读数据了。
 * 没接传感器时返回 BSP_MPU_ERR_ID，可以过一会儿再调（支持热插拔重试）。
 */
uint8_t  BSP_MPU6050_Check(void);

/* 读一次加速度，单位：LSB，±2g 量程下 16384 LSB = 1g。
 * 返回 BSP_MPU_OK 表示这次读成功（6 个字节一次突发读，数据是同一时刻的）
 */
uint8_t  BSP_MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az);

/* 读 WHO_AM_I 寄存器（正常应该是 0x68），调试接线时用 */
uint8_t  BSP_MPU6050_WhoAmI(void);

#endif /* __BSP_MPU6050_H */
