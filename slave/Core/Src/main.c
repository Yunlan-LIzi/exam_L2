/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under BSD 3-Clause license,
  * the "License"; You may not use this file except in compliance with the
  * License. You may obtain a copy of the License at:
  *                        opensource.org/licenses/BSD-3-Clause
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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 舵机 0° 对应的比较值（高电平 0.5ms），已按这只 SG-90 实测标定 */
static const uint16_t SERVO_CCR_MIN = 500u;

/* 舵机 180° 对应的比较值（高电平 2.4ms），已按这只 SG-90 实测标定 */
static const uint16_t SERVO_CCR_MAX = 2400u;

/* 角度上限（°） */
static const uint16_t ANGLE_MAX = 180u;
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static uint8_t s_rx_byte;
static uint8_t s_frame[5];
static uint8_t s_idx = 0;

volatile uint16_t g_target_angle = 90;
volatile uint8_t  g_new_frame    = 0u;   

static void Servo_SetAngle(uint16_t angle)
{
	if(angle > ANGLE_MAX) angle = ANGLE_MAX;     /* 用 ANGLE_MAX 限幅 */
	
	uint16_t ccr = (uint16_t)(SERVO_CCR_MIN + (uint32_t)angle * (SERVO_CCR_MAX - SERVO_CCR_MIN) / ANGLE_MAX);   /* 角度映射到 SERVO_CCR_MIN~SERVO_CCR_MAX */
	
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, ccr);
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

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
	Servo_SetAngle(90);
	HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
  /* USER CODE END 2 */ 

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		if (g_new_frame)
		{
			g_new_frame = 0u;
			Servo_SetAngle(g_target_angle);
			HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
		}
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance != USART1) return;
	
	uint8_t b = s_rx_byte;
	
	switch(s_idx)
	{
		case 0:
			s_frame[0] = b;
		  s_idx = (b == 0xAA) ? 1u : 0u;
		  break;
		
		case 1:
			s_frame[1] = b;
		  if      (b == 0x55)s_idx = 2u;
		  else if (b == 0xAA)s_idx = 1u;
		  else               s_idx = 0u;
		  break;
		
		default:
			s_frame[s_idx++] = b;
		  if(s_idx >= 5u)
			{
				uint8_t sum = s_frame[0] ^ s_frame[1] ^ s_frame[2] ^ s_frame[3];
				if(sum == s_frame[4])
				{
					uint16_t a = ((uint16_t)s_frame[2] << 8) | s_frame[3];
					g_target_angle = (a > ANGLE_MAX) ? ANGLE_MAX : a;   /* 用 ANGLE_MAX 限幅 */
					g_new_frame = 1u;
				}
				s_idx = 0u;
			}
			break;
		}
	HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
}
/* USER CODE END 4 */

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

#ifdef  USE_FULL_ASSERT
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

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
