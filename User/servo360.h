#ifndef _SERVO360_H_
#define _SERVO360_H_

#include "main.h"

/**
 * @brief 360 度连续旋转舵机控制器。
 *
 * 舵机使用标准 PWM 脉冲控制：stopCompare 为停止脉宽，
 * reverseCompare 和 forwardCompare 分别对应反转与正转的最大速度。
 * 这些比较值必须使用与定时器计数器相同的单位。
 */
typedef struct
{
    TIM_HandleTypeDef *htim; /**< PWM 定时器句柄。 */
    uint32_t channel;        /**< PWM 通道。 */
    uint32_t pwmPeriod;      /**< 定时器自动重装载值（ARR）。 */
    uint32_t reverseCompare; /**< 反转最大速度对应的比较值。 */
    uint32_t stopCompare;    /**< 停止脉宽对应的比较值。 */
    uint32_t forwardCompare; /**< 正转最大速度对应的比较值。 */
    uint8_t initialized;     /**< 非零表示已经成功初始化并启动 PWM。 */
} Servo360;

/**
 * @brief 初始化 360 舵机并启动指定的 PWM 通道。
 *
 * 定时器和 GPIO 必须已经通过 STM32CubeMX 完成配置。初始化时先输出停止
 * 脉宽，再启动 PWM，避免启动瞬间产生非预期动作。
 *
 * @param[out] servo 待初始化的舵机实例，不能为 NULL。
 * @param[in] htim 已完成 PWM 配置的定时器句柄，不能为 NULL。
 * @param[in] channel 要使用的 PWM 通道（TIM_CHANNEL_1 到 TIM_CHANNEL_4）。
 * @param[in] reverseCompare 反转最大速度对应的比较值。
 * @param[in] stopCompare 停止脉宽对应的比较值。
 * @param[in] forwardCompare 正转最大速度对应的比较值。
 * @return HAL_OK 初始化成功；HAL_ERROR 参数无效；其他值表示 PWM 启动失败。
 */
HAL_StatusTypeDef Servo360_Init(
    Servo360 *servo,
    TIM_HandleTypeDef *htim,
    uint32_t channel,
    uint32_t reverseCompare,
    uint32_t stopCompare,
    uint32_t forwardCompare
);

/**
 * @brief 设置 360 舵机的旋转速度。
 *
 * 速度会被限制在 -1.0f 到 1.0f：负值反转，正值正转，零值停止；NaN
 * 输入按停止处理。函数只修改比较值，不会启动或停止 PWM 通道。
 *
 * @param[in,out] servo 已成功初始化的舵机实例。
 * @param[in] speed 归一化速度，-1.0f 表示反转最大速度，1.0f 表示正转最大速度。
 */
void Servo360_SetSpeed(Servo360 *servo, float speed);

/**
 * @brief 让舵机停止旋转，但保持 PWM 通道运行。
 *
 * @param[in,out] servo 已成功初始化的舵机实例。
 */
void Servo360_Stop(Servo360 *servo);

/**
 * @brief 停止舵机 PWM 并清理实例状态。
 *
 * 函数会先输出停止脉宽，再停止 PWM 通道。反初始化后如需再次使用，必须
 * 重新调用 Servo360_Init()。
 *
 * @param[in,out] servo 已成功初始化的舵机实例。
 * @return HAL_OK 关闭成功；HAL_ERROR 表示实例未初始化；其他值表示 PWM 停止失败。
 */
HAL_StatusTypeDef Servo360_DeInit(Servo360 *servo);

/**
 * @brief 将归一化速度换算为定时器比较值。
 *
 * 这是无硬件副作用的换算函数，速度会被限制在 -1.0f 到 1.0f。参数不满足
 * reverseCompare <= stopCompare <= forwardCompare 或超出定时器周期时返回 0。
 *
 * @param[in] period 定时器自动重装载值（ARR）。
 * @param[in] speed 归一化速度，范围为 -1.0f 到 1.0f。
 * @param[in] reverseCompare 反转最大速度对应的比较值。
 * @param[in] stopCompare 停止脉宽对应的比较值。
 * @param[in] forwardCompare 正转最大速度对应的比较值。
 * @return 对应的定时器比较值；参数无效时返回 0。
 */
uint32_t Servo360_SpeedToCompare(
    uint32_t period,
    float speed,
    uint32_t reverseCompare,
    uint32_t stopCompare,
    uint32_t forwardCompare
);

#endif /* _SERVO360_H_ */
