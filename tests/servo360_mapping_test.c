#include "servo360.h"

#include <assert.h>
#include <math.h>

HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel)
{
    (void)htim;
    (void)channel;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *htim, uint32_t channel)
{
    (void)htim;
    (void)channel;
    return HAL_OK;
}

int main(void)
{
    TIM_TypeDef timer = {0};
    TIM_HandleTypeDef htim = {0};
    Servo360 servo = {0};

    timer.ARR = 65535U;
    htim.Instance = &timer;

    assert(Servo360_Init(&servo, &htim, TIM_CHANNEL_1, 1000U, 1500U, 2000U) == HAL_OK);
    assert(timer.CCR1 == 1500U);
    Servo360_SetSpeed(&servo, 0.5f);
    assert(timer.CCR1 == 1750U);
    Servo360_Stop(&servo);
    assert(timer.CCR1 == 1500U);
    assert(Servo360_DeInit(&servo) == HAL_OK);
    assert(servo.initialized == 0U);
    assert(Servo360_DeInit(&servo) == HAL_ERROR);

    assert(Servo360_SpeedToCompare(65535U, -1.0f, 1000U, 1500U, 2000U) == 1000U);
    assert(Servo360_SpeedToCompare(65535U, 0.0f, 1000U, 1500U, 2000U) == 1500U);
    assert(Servo360_SpeedToCompare(65535U, 1.0f, 1000U, 1500U, 2000U) == 2000U);
    assert(Servo360_SpeedToCompare(65535U, 0.5f, 1000U, 1500U, 2000U) == 1750U);
    assert(Servo360_SpeedToCompare(65535U, -0.5f, 1000U, 1500U, 2000U) == 1250U);
    assert(Servo360_SpeedToCompare(65535U, 2.0f, 1000U, 1500U, 2000U) == 2000U);
    assert(Servo360_SpeedToCompare(65535U, -2.0f, 1000U, 1500U, 2000U) == 1000U);
    assert(Servo360_SpeedToCompare(65535U, NAN, 1000U, 1500U, 2000U) == 1500U);
    assert(Servo360_SpeedToCompare(65535U, 0.0f, 1500U, 1000U, 2000U) == 0U);
    return 0;
}
