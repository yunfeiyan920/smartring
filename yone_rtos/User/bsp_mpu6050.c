#include "bsp_mpu6050.h"
#include "bsp_delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* ============================================================
 * MPU6050 寄存器
 * ============================================================ */
#define MPU_ADDR            0x68        /* 7 位地址；AD0 接高就是 0x69 */
#define MPU_ADDR_W          ((MPU_ADDR << 1) | 0)
#define MPU_ADDR_R          ((MPU_ADDR << 1) | 1)

#define MPU_REG_SMPLRT_DIV  0x19        /* 采样率分频 */
#define MPU_REG_CONFIG      0x1A        /* 数字低通滤波 */
#define MPU_REG_GYRO_CFG    0x1B        /* 陀螺量程 */
#define MPU_REG_ACCEL_CFG   0x1C        /* 加速度量程 */
#define MPU_REG_ACCEL_XOUT  0x3B        /* 加速度 6 字节 + 温度 2 字节的起点 */
#define MPU_REG_PWR_MGMT_1  0x6B        /* 电源管理 1 */
#define MPU_REG_WHO_AM_I    0x75

/* ============================================================
 * 软件 I2C：引脚用开漏输出，读 SDA 时直接读输入寄存器
 * （开漏输出高电平时引脚被上拉电阻拉高，等于释放总线）
 * 时序靠 BSP_DelayUs() 的 1us 跑表，所以必须先 BSP_Delay_Init()
 * ============================================================ */
#define MPU_I2C_DELAY_US    ( 2 )       /* 半周期 2us，约 250kHz，稳当 */

static void MPU_I2C_Delay(void)
{
    BSP_DelayUs(MPU_I2C_DELAY_US);
}

static void SCL_H(void) { GPIO_SetBits(BSP_MPU_SCL_PORT, BSP_MPU_SCL_PIN); }
static void SCL_L(void) { GPIO_ResetBits(BSP_MPU_SCL_PORT, BSP_MPU_SCL_PIN); }
static void SDA_H(void) { GPIO_SetBits(BSP_MPU_SDA_PORT, BSP_MPU_SDA_PIN); }
static void SDA_L(void) { GPIO_ResetBits(BSP_MPU_SDA_PORT, BSP_MPU_SDA_PIN); }

static uint8_t SDA_Read(void)
{
    return (uint8_t)GPIO_ReadInputDataBit(BSP_MPU_SDA_PORT, BSP_MPU_SDA_PIN);
}

static void MPU_I2C_Start(void)
{
    SDA_H();
    SCL_H();
    MPU_I2C_Delay();
    SDA_L();                    /* SCL 高电平期间 SDA 由高变低 = 起始 */
    MPU_I2C_Delay();
    SCL_L();
    MPU_I2C_Delay();
}

static void MPU_I2C_Stop(void)
{
    SDA_L();
    MPU_I2C_Delay();
    SCL_H();                    /* SCL 高电平期间 SDA 由低变高 = 停止 */
    MPU_I2C_Delay();
    SDA_H();
    MPU_I2C_Delay();
}

/* 发一个字节，返回 0 表示从机应答（ACK），1 表示无应答（NACK） */
static uint8_t MPU_I2C_WriteByte(uint8_t byte)
{
    uint8_t i;
    uint8_t nack;

    for (i = 0; i < 8; i++)
    {
        if ((byte & 0x80) != 0)
        {
            SDA_H();
        }
        else
        {
            SDA_L();
        }

        MPU_I2C_Delay();
        SCL_H();
        MPU_I2C_Delay();
        SCL_L();
        MPU_I2C_Delay();

        byte = (uint8_t)(byte << 1);
    }

    /* 第 9 个时钟：主机释放 SDA，看从机拉不拉低 */
    SDA_H();
    MPU_I2C_Delay();
    SCL_H();
    MPU_I2C_Delay();
    nack = SDA_Read();
    SCL_L();
    MPU_I2C_Delay();

    return nack;
}

/* 读一个字节；ack = 1 时给从机应答（还要继续读），0 时给 NACK（最后一个字节） */
static uint8_t MPU_I2C_ReadByte(uint8_t ack)
{
    uint8_t i;
    uint8_t byte = 0;

    SDA_H();                    /* 释放 SDA，交给从机驱动 */

    for (i = 0; i < 8; i++)
    {
        byte = (uint8_t)(byte << 1);

        SCL_H();
        MPU_I2C_Delay();
        if (SDA_Read() != 0)
        {
            byte = (uint8_t)(byte | 0x01);
        }
        SCL_L();
        MPU_I2C_Delay();
    }

    if (ack != 0)
    {
        SDA_L();
    }
    else
    {
        SDA_H();
    }

    MPU_I2C_Delay();
    SCL_H();
    MPU_I2C_Delay();
    SCL_L();
    MPU_I2C_Delay();
    SDA_H();

    return byte;
}

/* ============================================================
 * 寄存器读写
 * ============================================================ */
static uint8_t MPU_WriteReg(uint8_t reg, uint8_t val)
{
    uint8_t err = 0;

    MPU_I2C_Start();

    if (MPU_I2C_WriteByte(MPU_ADDR_W) != 0) { err = 1; }
    else if (MPU_I2C_WriteByte(reg)    != 0) { err = 1; }
    else if (MPU_I2C_WriteByte(val)    != 0) { err = 1; }

    MPU_I2C_Stop();

    return err;
}

static uint8_t MPU_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t err = 0;

    MPU_I2C_Start();
    if (MPU_I2C_WriteByte(MPU_ADDR_W) != 0) { err = 1; }
    if (err == 0 && MPU_I2C_WriteByte(reg) != 0) { err = 1; }

    if (err == 0)
    {
        MPU_I2C_Start();        /* 重复起始：切到读 */

        if (MPU_I2C_WriteByte(MPU_ADDR_R) != 0)
        {
            err = 1;
        }
        else
        {
            for (i = 0; i < len; i++)
            {
                buf[i] = MPU_I2C_ReadByte((uint8_t)((i + 1u < len) ? 1 : 0));
            }
        }
    }

    MPU_I2C_Stop();

    return err;
}

/* ============================================================
 * 对外接口
 * ============================================================ */
void BSP_MPU6050_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;

    RCC_APB2PeriphClockCmd(BSP_MPU_GPIO_CLK, ENABLE);

    /* 两根线都是开漏输出：输出 1 = 释放总线（靠上拉拉高），输出 0 = 拉低 */
    GPIO_InitStruct.GPIO_Pin   = BSP_MPU_SCL_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_OD;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_MPU_SCL_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.GPIO_Pin   = BSP_MPU_SDA_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_Out_OD;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BSP_MPU_SDA_PORT, &GPIO_InitStruct);

    /* 总线空闲：两根线都是高 */
    SDA_H();
    SCL_H();
}

uint8_t BSP_MPU6050_WhoAmI(void)
{
    uint8_t id = 0x00;

    if (MPU_ReadRegs(MPU_REG_WHO_AM_I, &id, 1) != 0)
    {
        return 0x00;
    }

    return id;
}

uint8_t BSP_MPU6050_Check(void)
{
    uint8_t id;

    id = BSP_MPU6050_WhoAmI();

    if (id != MPU_ADDR)
    {
        return BSP_MPU_ERR_ID;      /* 读不到 0x68：接线 / 供电 / AD0 接了高电平 */
    }

    /* 1) 唤醒：退出睡眠，时钟源用内部 8M 的陀螺 X 轴 PLL 也行，
     *    这里用最简单的一步：把 sleep 位清 0，内部 8MHz 振荡器先用着
     */
    if (MPU_WriteReg(MPU_REG_PWR_MGMT_1, 0x00) != 0)
    {
        return BSP_MPU_ERR_I2C;
    }

    vTaskDelay(pdMS_TO_TICKS(20));       /* 等它上电稳定 */

    /* 2) 采样率：内部 1kHz / (1 + 9) = 100Hz（我们 50Hz 去读，够用） */
    (void)MPU_WriteReg(MPU_REG_SMPLRT_DIV, 0x09);

    /* 3) 数字低通滤波 44Hz：滤掉手抖的高频噪声，计步更干净 */
    (void)MPU_WriteReg(MPU_REG_CONFIG, 0x03);

    /* 4) 陀螺 ±500°/s（计步不用，但顺手配了，静止时陀螺数据不会溢出） */
    (void)MPU_WriteReg(MPU_REG_GYRO_CFG, 0x08);

    /* 5) 加速度 ±2g：16384 LSB = 1g，计步的分辨率最好 */
    (void)MPU_WriteReg(MPU_REG_ACCEL_CFG, 0x00);

    vTaskDelay(pdMS_TO_TICKS(20));

    return BSP_MPU_OK;
}

uint8_t BSP_MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az)
{
    uint8_t buf[6];

    if (ax == NULL || ay == NULL || az == NULL)
    {
        return BSP_MPU_ERR_I2C;
    }

    /* 0x3B 开始连续读 6 个字节：AXH AXL AYH AYL AZH AZL，高字节在前 */
    if (MPU_ReadRegs(MPU_REG_ACCEL_XOUT, buf, 6) != 0)
    {
        return BSP_MPU_ERR_I2C;
    }

    *ax = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    *ay = (int16_t)(((uint16_t)buf[2] << 8) | buf[3]);
    *az = (int16_t)(((uint16_t)buf[4] << 8) | buf[5]);

    return BSP_MPU_OK;
}
