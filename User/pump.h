#ifndef PUMP_H_
#define PUMP_H_

#include "main.h"

/**
 * @brief 单路 PWM 水泵控制器。
 *
 * 使用前先通过 STM32CubeMX 配置好定时器 PWM 和对应 GPIO，再调用
 * Pump_Init() 绑定定时器通道并启动 PWM。速度输入使用 0.0f 到 1.0f
 * 的归一化小数：0.0f 表示泵的零速控制状态（输出 10% 占空比），
 * 1.0f 表示满速（输出 100% 占空比）。需要真正关闭输出时调用
 * Pump_Stop()。
 */
typedef struct
{
    TIM_HandleTypeDef *htim; /**< PWM 定时器句柄。 */
    uint32_t channel;        /**< PWM 通道，例如 TIM_CHANNEL_1。 */
    uint32_t pwmPeriod;      /**< 定时器自动重装载值（ARR）。 */
    uint8_t initialized;     /**< 非零表示已经成功初始化并启动 PWM。 */
} Pump;

/**
 * @brief 初始化水泵并启动指定的 PWM 通道。
 *
 * 初始化会先将比较值清零，避免启动瞬间误动作。定时器及 GPIO 必须
 * 已经由 CubeMX 初始化完成；成功后可调用 Pump_SetSpeed() 调速。
 *
 * @param[out] pump 水泵控制器对象，不能为 NULL。
 * @param[in] htim 已完成 PWM 配置的定时器句柄，不能为 NULL。
 * @param[in] channel 要使用的 PWM 通道（TIM_CHANNEL_1 到 TIM_CHANNEL_4）。
 * @return HAL_OK 初始化成功；HAL_ERROR 参数无效；其他值表示 PWM 启动失败。
 */
HAL_StatusTypeDef Pump_Init(
    Pump *pump,
    TIM_HandleTypeDef *htim,
    uint32_t channel
);

/**
 * @brief 设置水泵速度。
 *
 * 输入会被限制在 0.0f 到 1.0f。映射关系为
 * `占空比 = 10% + 90% * speed`：speed 为 0.0f 时输出 10%，
 * speed 为 1.0f 时输出 100%，中间值线性变化。NaN 输入会将输出关闭。
 * 调用本函数前必须先成功调用 Pump_Init()。
 *
 * @param[in,out] pump 已初始化的水泵控制器对象。
 * @param[in] speed 归一化速度，范围为 0.0f 到 1.0f。
 */
void Pump_SetSpeed(Pump *pump, float speed);

/**
 * @brief 停止水泵输出。
 *
 * 将比较值设置为 0%，但不关闭 PWM 通道；之后可以直接调用
 * Pump_SetSpeed() 重新运行水泵。
 *
 * @param[in,out] pump 已初始化的水泵控制器对象。
 */
void Pump_Stop(Pump *pump);

/**
 * @brief 关闭水泵 PWM 并释放控制器状态。
 *
 * 函数会先输出 0%，再停止 PWM 通道。反初始化后若要再次使用，需重新
 * 调用 Pump_Init()。
 *
 * @param[in,out] pump 已初始化的水泵控制器对象。
 * @return HAL_OK 关闭成功；HAL_ERROR 控制器未初始化或停止失败。
 */
HAL_StatusTypeDef Pump_DeInit(Pump *pump);

/**
 * @brief 将归一化速度换算为定时器比较值。
 *
 * 这是无硬件副作用的换算函数，便于检查占空比映射。speed 会被限制在
 * 0.0f 到 1.0f；NaN 或 period 为 0 时返回 0。
 *
 * @param[in] period 定时器自动重装载值（ARR）。
 * @param[in] speed 归一化速度，范围为 0.0f 到 1.0f。
 * @return 对应的定时器比较值。
 */
uint32_t Pump_SpeedToCompare(uint32_t period, float speed);

#endif /* PUMP_H_ */
