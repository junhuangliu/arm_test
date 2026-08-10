#include "servo_position.h"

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
    ServoPosition servo = {0};

    timer.ARR = 65535U;
    htim.Instance = &timer;

    assert(ServoPosition_GetCompare(65535U, -1.0f, 500U, 1500U, 2500U) == 500U);
    assert(ServoPosition_GetCompare(65535U, 0.0f, 500U, 1500U, 2500U) == 1500U);
    assert(ServoPosition_GetCompare(65535U, 1.0f, 500U, 1500U, 2500U) == 2500U);
    assert(ServoPosition_GetCompare(65535U, 0.25f, 500U, 1500U, 2500U) == 1750U);
    assert(ServoPosition_GetCompare(65535U, -0.25f, 500U, 1500U, 2500U) == 1250U);
    assert(ServoPosition_GetCompare(65535U, NAN, 500U, 1500U, 2500U) == 1500U);

    assert(ServoPosition_Init(&servo, &htim, TIM_CHANNEL_1, 500U, 1500U, 2500U) == HAL_OK);
    assert(timer.CCR1 == 1500U);
    ServoPosition_SetPosition(&servo, 0.5f);
    assert(timer.CCR1 == 2000U);
    ServoPosition_Stop(&servo);
    assert(timer.CCR1 == 1500U);
    assert(ServoPosition_DeInit(&servo) == HAL_OK);
    assert(servo.initialized == 0U);
    assert(ServoPosition_DeInit(&servo) == HAL_ERROR);

    return 0;
}
