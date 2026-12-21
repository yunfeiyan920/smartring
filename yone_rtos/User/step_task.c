#include "app_config.h"
#include "bsp_mpu6050.h"
#include "bsp_usart.h"

/* ============================================================
 * 任务 7：计步（MPU6050 加速度）
 *
 * 原理（不用复杂的计步算法，讲解也讲得清楚）：
 *   1) 50Hz 读一次三轴加速度，算出合加速度 |a|
 *      |a| = sqrt(ax² + ay² + az²)，静止时约等于 1g
 *   2) 用一阶低通把 |a| 平滑出"重力基线"，|a| - 基线 = 走路的动态分量
 *   3) 动态分量先冲过 TH_HIGH（0.20g），再落回 TH_LOW（0.02g），
 *      而且这一拱的峰值超过 TH_PEAK（0.30g），就算一步
 *   4) 两步之间至少隔 250ms，防止一步被算成两三步
 *
 * 全程不要浮点运算，也不调 sqrt()：|a| 用整数开方算，
 * 阈值直接用 MPU 的原始单位（16384 = 1g），省 Flash、快。
 * ============================================================ */

#define STEP_SAMPLE_MS      ( 20 )      /* 采样周期 20ms = 50Hz */
#define STEP_LP_SHIFT       ( 5 )       /* 低通系数 1/32，时间常数约 0.6s */
#define STEP_TH_HIGH        ( 3300 )    /* 0.20g，进入"上升段"的门槛 */
#define STEP_TH_PEAK        ( 4900 )    /* 0.30g，峰值必须超过才算一步 */
#define STEP_TH_LOW         ( 300 )     /* 0.02g，落回这个值以下算一拱结束 */
#define STEP_MIN_GAP_MS     ( 250 )     /* 两步最小间隔 */
#define STEP_IDLE_RESET_MS  ( 3000 )    /* 静止 3s 后重置基线与状态 */
#define STEP_RETRY_MS       ( 1000 )    /* 传感器不在线时，每秒重试探测一次 */

/* 整数开方：16 次循环，比调 sqrtf 快，也不占浮点栈 */
static uint32_t STEP_Isqrt(uint32_t n)
{
    uint32_t rem = 0;
    uint32_t root = 0;
    uint8_t  i;

    for (i = 0; i < 16; i++)
    {
        root = root << 1;
        rem = (rem << 2) | (n >> 30);
        n = n << 2;

        if (root < rem)
        {
            rem -= (root + 1u);
            root += 2u;
        }
    }

    return root >> 1;
}

/* ===== 任务 7：计步 =====
 * 传感器不在线时每 1s 重试一次探测（插上就能用，不用复位）；
 * 在线时 50Hz 采样，识破一次拱起就 g_step_count++
 */
void step_task(void *pvParameters)
{
    int16_t  ax;
    int16_t  ay;
    int16_t  az;
    uint32_t mag;
    int32_t  lp = 0;                    /* 重力基线 */
    int32_t  dyn;                       /* 动态分量 = mag - lp */
    int32_t  peak = 0;                  /* 本拱的峰值 */
    uint8_t  rising = 0;                /* 0 = 空闲，1 = 正在上升 */
    uint8_t  fail_cnt = 0;
    TickType_t last_step = 0;
    TickType_t last_move = 0;
    TickType_t now;

    (void)pvParameters;

    g_mpu_ok = 0;

    /* 上电先探测一次，等串口把开机说明打完再干活 */
    vTaskDelay(pdMS_TO_TICKS(300));
    (void)BSP_MPU6050_Check();

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(STEP_SAMPLE_MS));

        if (BSP_MPU6050_ReadAccel(&ax, &ay, &az) != BSP_MPU_OK)
        {
            /* 读失败：可能线松了。连续失败够多就当它掉线，重新探测 */
            if (fail_cnt < 5)
            {
                fail_cnt++;
            }

            if (fail_cnt >= 5)
            {
                g_mpu_ok = 0;
                lp       = 0;
                rising   = 0;
                (void)BSP_MPU6050_Check();       /* 这里是"重试探测"，成功了下一轮接着采 */
            }

            continue;
        }

        fail_cnt = 0;
        if (g_mpu_ok == 0)
        {
            g_mpu_ok = 1;
            lp = 0;                          /* 刚上线，基线重新建立 */
        }

        /* ---- 1) 合加速度（原始单位，16384 ≈ 1g） ---- */
        mag = STEP_Isqrt((uint32_t)((int32_t)ax * ax) +
                         (uint32_t)((int32_t)ay * ay) +
                         (uint32_t)((int32_t)az * az));

        /* ---- 2) 一阶低通求重力基线 ---- */
        if (lp == 0)
        {
            lp = (int32_t)mag;
        }

        lp += (((int32_t)mag - lp) >> STEP_LP_SHIFT);
        dyn = (int32_t)mag - lp;

        now = xTaskGetTickCount();

        /* ---- 3) 峰值 + 门槛判定 ---- */
        if (rising == 0)
        {
            if (dyn > STEP_TH_HIGH)
            {
                rising = 1;
                peak   = dyn;
            }
        }
        else
        {
            if (dyn > peak)
            {
                peak = dyn;
            }

            if (dyn < STEP_TH_LOW)          /* 一拱结束了 */
            {
                if ((peak > STEP_TH_PEAK) &&
                    ((TickType_t)(now - last_step) >= pdMS_TO_TICKS(STEP_MIN_GAP_MS)))
                {
                    g_step_count = g_step_count + 1u;
                    last_step = now;
                }

                rising = 0;
                peak   = 0;
            }
        }

        /* ---- 4) 长时间没动静就把基线拉回当前值，防止漂移导致误计 ---- */
        if (mag > (uint32_t)(lp + STEP_TH_HIGH))
        {
            last_move = now;
        }

        if ((TickType_t)(now - last_move) > pdMS_TO_TICKS(STEP_IDLE_RESET_MS))
        {
            lp     = (int32_t)mag;
            rising = 0;
            peak   = 0;
        }
    }
}
