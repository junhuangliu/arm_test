#include "pump.h"

static uint8_t Pump_IsValidChannel(uint32_t channel)
{
    return (channel == TIM_CHANNEL_1) ||
           (channel == TIM_CHANNEL_2) ||
           (channel == TIM_CHANNEL_3) ||
           (channel == TIM_CHANNEL_4);
}

static uint8_t Pump_IsReady(const Pump *pump)
{
    return (pump != NULL) &&
           (pump->htim != NULL) &&
           (pump->htim->Instance != NULL) &&
           (pump->initialized != 0U);
}

uint32_t Pump_SpeedToCompare(uint32_t period, float speed)
{
    if ((period == 0U) || (speed != speed))
    {
        return 0U;
    }

    if (speed <= 0.0f)
    {
        return period / 10U;
    }

    if (speed >= 1.0f)
    {
        return period;
    }

    return (uint32_t)((float)period * (0.1f + (0.9f * speed)));
}

HAL_StatusTypeDef Pump_Init(
    Pump *pump,
    TIM_HandleTypeDef *htim,
    uint32_t channel
)
{
    if ((pump == NULL) ||
        (htim == NULL) ||
        (htim->Instance == NULL) ||
        !Pump_IsValidChannel(channel))
    {
        return HAL_ERROR;
    }

    const uint32_t pwmPeriod = __HAL_TIM_GET_AUTORELOAD(htim);
    if (pwmPeriod == 0U)
    {
        return HAL_ERROR;
    }

    pump->htim = htim;
    pump->channel = channel;
    pump->pwmPeriod = pwmPeriod;
    pump->initialized = 0U;

    __HAL_TIM_SET_COMPARE(htim, channel, 0U);

    const HAL_StatusTypeDef status = HAL_TIM_PWM_Start(htim, channel);
    if (status != HAL_OK)
    {
        pump->htim = NULL;
        pump->channel = 0U;
        pump->pwmPeriod = 0U;
        return status;
    }

    pump->initialized = 1U;
    return HAL_OK;
}

void Pump_SetSpeed(Pump *pump, float speed)
{
    if (!Pump_IsReady(pump))
    {
        return;
    }

    __HAL_TIM_SET_COMPARE(
        pump->htim,
        pump->channel,
        Pump_SpeedToCompare(pump->pwmPeriod, speed)
    );
}

void Pump_Stop(Pump *pump)
{
    if (!Pump_IsReady(pump))
    {
        return;
    }

    __HAL_TIM_SET_COMPARE(pump->htim, pump->channel, 0U);
}

HAL_StatusTypeDef Pump_DeInit(Pump *pump)
{
    if (!Pump_IsReady(pump))
    {
        return HAL_ERROR;
    }

    Pump_Stop(pump);
    const HAL_StatusTypeDef status = HAL_TIM_PWM_Stop(pump->htim, pump->channel);

    pump->initialized = 0U;
    pump->htim = NULL;
    pump->channel = 0U;
    pump->pwmPeriod = 0U;

    return status;
}
