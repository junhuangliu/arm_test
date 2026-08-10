/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "servo360.h"
#include "servo_position.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_uart.h"
#include "SYN6288.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
ServoPosition servo_yaw;
ServoPosition servo_first_arm;
ServoPosition servo_second_arm;

uint8_t receive_data[2];

#define UART1_RX_BUF_SIZE  128
uint8_t uart1_rx_buffer[UART1_RX_BUF_SIZE];
uint16_t uart1_rx_len = 0;
volatile uint8_t uart1_data_ready = 0;

#define UART3_RX_BUF_SIZE  128      // 根据你预期的最长字符串设置，建议不小于 64

uint8_t uart3_rx_buffer[UART3_RX_BUF_SIZE];   // 存放接收数据的数组（这就是“给定字符串数组”）
uint16_t uart3_rx_len = 0;                    // 记录本次实际接收的字节数
volatile uint8_t uart3_data_ready = 0;        // 标志位：主循环通过它知道有新数据


char msg[50];

uint8_t transmit_data[30];
uint8_t arm_state;

float x, y, z;//x,y轴的坐标，z轴角度
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
static void MPU_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  // if (huart == &huart1)
  // {
  //   switch (receive_data[0])
  //   {
  //   case 0x01:
  //     arm_state = receive_data[1];
  //     sprintf((char *)transmit_data, "Arm Moving: %d\r\n", arm_state);
  //     HAL_UART_Transmit(&huart1, transmit_data, strlen((char *)transmit_data), HAL_MAX_DELAY);
  //     break;
  //   case 0x02:
  //     SYN_FrameInfo(&huart2, 0, (uint8_t *)"[v7][m0][t3]ABCDE");
  //     break;
  //   default:
  //     break;
  //   }
  //   HAL_UART_Receive_IT(&huart1, receive_data, 2);
  // }
  
}

// 新增：UART3 空闲中断事件回调
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{   
  if (huart == &huart1)   // 新增 UART1 处理,并且注释原来的rxcltcallback函数
    {
        uart1_rx_len = Size;
        if (uart1_rx_len < UART1_RX_BUF_SIZE)
            uart1_rx_buffer[uart1_rx_len] = '\0';
        uart1_data_ready = 1;
        HAL_UARTEx_ReceiveToIdle_IT(&huart1, uart1_rx_buffer, UART1_RX_BUF_SIZE);
    }

    else if (huart == &huart3)
    {
        // 1. 保存实际接收长度
        uart3_rx_len = Size;

        // 2. 此时 uart3_rx_buffer 中存放了 Size 个字节的有效数据
        //    （注意：这些数据不一定以 '\0' 结尾，如果您要当作字符串用，可以手动加结束符）
        //    例如：如果 Size < UART3_RX_BUF_SIZE，可加入字符串结束符
        if (uart3_rx_len < UART3_RX_BUF_SIZE)
        {
            uart3_rx_buffer[uart3_rx_len] = '\0';   // 追加结束符，方便 printf 等
        }

        // 3. 置标志，通知主循环处理
        uart3_data_ready = 1;

        // 4. 【重要】重新启动下一次空闲中断接收
        //    注意：必须重新调用，否则只能接收一次
        HAL_UARTEx_ReceiveToIdle_IT(&huart3, uart3_rx_buffer, UART3_RX_BUF_SIZE);
    }

}
char* parse_float(char* str, float* val) {
    // 跳过空白字符（如 \r, \n, 空格）
    while (*str == ' ' || *str == '\r' || *str == '\n') str++;
    
    // 处理符号
    int sign = 1;
    if (*str == '-') { sign = -1; str++; }
    else if (*str == '+') { str++; }
    
    // 解析整数部分
    int int_part = 0;
    while (*str >= '0' && *str <= '9') {
        int_part = int_part * 10 + (*str - '0');
        str++;
    }
    
    // 解析小数部分
    float frac_part = 0.0f;
    float divisor = 1.0f;
    if (*str == '.') {
        str++;
        while (*str >= '0' && *str <= '9') {
            divisor *= 10.0f;
            frac_part += (*str - '0') / divisor;
            str++;
        }
    }
    
    *val = sign * (int_part + frac_part);
    return str;  // 指向当前解析位置（逗号或换行）
}
// 将浮点数转换为 “整数.三位小数” 格式的字符串，返回写入的字符数
int float_to_str(float val, char* buf) {
    int sign = 1;
    if (val < 0) { sign = -1; val = -val; }
    int int_part = (int)val;
    int frac_part = (int)((val - int_part) * 1000 + 0.5f);  // 四舍五入到3位
    if (frac_part >= 1000) { frac_part -= 1000; int_part += 1; }
    if (sign < 0) {
        return sprintf(buf, "-%d.%03d", int_part, frac_part);
    } else {
        return sprintf(buf, "%d.%03d", int_part, frac_part);
    }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM8_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(500);
  ServoPosition_Init(&servo_yaw, &htim8, TIM_CHANNEL_1, 500, 1500, 2500);
  ServoPosition_Init(&servo_first_arm, &htim8, TIM_CHANNEL_2, 500, 1500, 2500);
  ServoPosition_Init(&servo_second_arm, &htim8, TIM_CHANNEL_3, 500, 1500, 2500);
  arm_state = 0;

  //HAL_UART_Receive_IT(&huart1, receive_data, 2);
  HAL_UARTEx_ReceiveToIdle_IT(&huart1, uart1_rx_buffer, UART1_RX_BUF_SIZE);
  // 启动 UART3 空闲中断接收（最大 UART3_RX_BUF_SIZE 字节）
  HAL_UARTEx_ReceiveToIdle_IT(&huart3, uart3_rx_buffer, UART3_RX_BUF_SIZE);
  
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  sprintf(msg, "Servo Control Initialized\r\n");
  float a=0.5;
  int b=0;
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    
    //     // 可选：打印解析结果
    // }
    
        // 此时 uart3_rx_buffer 中存放着完整字符串，末尾有 '\0'
        // 建议先打印长度和原始内容（十六进制）以确认
        // 调试：打印十六进制（可选）
        
    // 打印长度和原始字符串（确保以 %s 输出，看是否显示完整）
    
    // 1. 直接打印长度和第一个字节的十六进制
    
        //char* p = (char*)uart3_rx_buffer;
        char* p = (char*)uart1_rx_buffer;//这里可以改为uart3_rx_buffer，取决于你想解析哪个串口的数据
        float v1, v2, v3;
        p = parse_float(p, &v1);
        if (*p == ',') p++;
        p = parse_float(p, &v2);
        if (*p == ',') p++;
        p = parse_float(p, &v3);
        
        char s1[16], s2[16], s3[16];
        float_to_str(v1, s1);
        float_to_str(v2, s2);
        float_to_str(v3, s3);
        
        char msg[64];
        sprintf(msg, "Parsed: %s, %s, %s\r\n", s1, s2, s3);
        HAL_UART_Transmit(&huart1, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
    



    HAL_Delay(500);
    if(v1==0||v2==0||v3==0)
    {v1=0.5;v2=-0.5;v3=-0.5;}
      ServoPosition_SetPosition(&servo_yaw, v1);
      ServoPosition_SetPosition(&servo_first_arm, v2);
      ServoPosition_SetPosition(&servo_second_arm, v3);
      //test
      //test
      //test
      // if(a>=1.0||a<=0.0)
      // {
      //   b=!b;
      // }
      // if(b)
      // {
      //   a+=0.01;
      // }
      // else
      // {
      //   a-=0.01;
      // }
    
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 5;
  RCC_OscInitStruct.PLL.PLLN = 80;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_2;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_UART5|RCC_PERIPHCLK_USART1
                              |RCC_PERIPHCLK_USART2|RCC_PERIPHCLK_USART3;
  PeriphClkInitStruct.PLL2.PLL2M = 5;
  PeriphClkInitStruct.PLL2.PLL2N = 40;
  PeriphClkInitStruct.PLL2.PLL2P = 2;
  PeriphClkInitStruct.PLL2.PLL2Q = 4;
  PeriphClkInitStruct.PLL2.PLL2R = 2;
  PeriphClkInitStruct.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_2;
  PeriphClkInitStruct.PLL2.PLL2VCOSEL = RCC_PLL2VCOWIDE;
  PeriphClkInitStruct.PLL2.PLL2FRACN = 0;
  PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_PLL2;
  PeriphClkInitStruct.Usart16ClockSelection = RCC_USART16CLKSOURCE_PLL2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
