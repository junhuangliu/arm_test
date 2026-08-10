#include "servo360.h"

static uint8_t Servo360_IsValidChannel(uint32_t channel)
{
    return (channel == TIM_CHANNEL_1) ||
           (channel == TIM_CHANNEL_2) ||
           (channel == TIM_CHANNEL_3) ||
           (channel == TIM_CHANNEL_4);
}

static uint8_t Servo360_IsReady(const Servo360 *servo)
{
    return (servo != NULL) &&
           (servo->htim != NULL) &&
           (servo->htim->Instance != NULL) &&
           (servo->initialized != 0U);
}

static void Servo360_Clear(Servo360 *servo)
{
    servo->htim = NULL;
    servo->channel = 0U;
    servo->pwmPeriod = 0U;
    servo->reverseCompare = 0U;
    servo->stopCompare = 0U;
    servo->forwardCompare = 0U;
    servo->initialized = 0U;
}

uint32_t Servo360_SpeedToCompare(
    uint32_t period,
    float speed,
    uint32_t reverseCompare,
    uint32_t stopCompare,
    uint32_t forwardCompare
)
{
    if ((period == 0U) ||
        (reverseCompare > stopCompare) ||
        (stopCompare > forwardCompare) ||
        (forwardCompare > period))
    {
        return 0U;
    }

    if (speed != speed)
    {
        return stopCompare;
    }

    if (speed <= -1.0f)
    {
        return reverseCompare;
    }

    if (speed >= 1.0f)
    {
        return forwardCompare;
    }

    if (speed < 0.0f)
    {
        return stopCompare -
               (uint32_t)((float)(stopCompare - reverseCompare) * (-speed));
    }

    return stopCompare +
           (uint32_t)((float)(forwardCompare - stopCompare) * speed);
}

HAL_StatusTypeDef Servo360_Init(
    Servo360 *servo,
    TIM_HandleTypeDef *htim,
    uint32_t channel,
    uint32_t reverseCompare,
    uint32_t stopCompare,
    uint32_t forwardCompare
)
{
    if ((servo == NULL) ||
        (htim == NULL) ||
        (htim->Instance == NULL) ||
        !Servo360_IsValidChannel(channel))
    {
        return HAL_ERROR;
    }

    const uint32_t pwmPeriod = __HAL_TIM_GET_AUTORELOAD(htim);
    if ((pwmPeriod == 0U) ||
        (reverseCompare > stopCompare) ||
        (stopCompare > forwardCompare) ||
        (forwardCompare > pwmPeriod))
    {
        return HAL_ERROR;
    }

    servo->htim = htim;
    servo->channel = channel;
    servo->pwmPeriod = pwmPeriod;
    servo->reverseCompare = reverseCompare;
    servo->stopCompare = stopCompare;
    servo->forwardCompare = forwardCompare;
    servo->initialized = 0U;

    __HAL_TIM_SET_COMPARE(htim, channel, stopCompare);

    const HAL_StatusTypeDef status = HAL_TIM_PWM_Start(htim, channel);
    if (status != HAL_OK)
    {
        Servo360_Clear(servo);
        return status;
    }

    servo->initialized = 1U;
    return HAL_OK;
}

void Servo360_SetSpeed(Servo360 *servo, float speed)
{
    if (!Servo360_IsReady(servo))
    {
        return;
    }

    __HAL_TIM_SET_COMPARE(
        servo->htim,
        servo->channel,
        Servo360_SpeedToCompare(
            servo->pwmPeriod,
            speed,
            servo->reverseCompare,
            servo->stopCompare,
            servo->forwardCompare
        )
    );
}

void Servo360_Stop(Servo360 *servo)
{
    if (!Servo360_IsReady(servo))
    {
        return;
    }

    __HAL_TIM_SET_COMPARE(servo->htim, servo->channel, servo->stopCompare);
}

HAL_StatusTypeDef Servo360_DeInit(Servo360 *servo)
{
    if (!Servo360_IsReady(servo))
    {
        return HAL_ERROR;
    }

    Servo360_Stop(servo);
    const HAL_StatusTypeDef status =
        HAL_TIM_PWM_Stop(servo->htim, servo->channel);
    Servo360_Clear(servo);
    return status;
}
