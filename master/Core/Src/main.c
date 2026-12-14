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
#include "adc.h"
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
/* ===== 任务二（上位机 / master）参数：原宏定义改为普通变量 ===== */

/* ADC 满量程：12 位 ADC 的输出范围 0~4095 */
static const uint32_t ADC_FULL_SCALE = 4095u;

/* 角度上限：电位器 0~3.3V 映射为 0~180° */
static const uint32_t ANGLE_MAX = 180u;

/* 发送周期：20ms 发一帧（与舵机 50Hz 刷新保持一致） */
static const uint32_t SEND_PERIOD_MS = 20u;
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
/* =====================================================================
 * 任务二（上位机 / master）：电位器 ADC -> 角度 -> 组帧 -> 串口发送
 *   帧格式：0xAA 0x55 angleH angleL XOR（5 字节，115200 8N1）
 *   每 20ms 发送一帧，使用 USART1（PA9=TX，PA10=RX）
 * ===================================================================== */

/* 发送缓冲区：一帧 5 字节 */
static uint8_t s_tx_buf[5];

/**
  * @brief  将角度按协议打包成 5 字节帧，并通过 USART1 发送出去
  * @param  angle 角度（0~180）
  * @note   帧格式：帧头 AA 55 + 角度高字节 + 角度低字节 + 异或校验
  *         校验值 = 前 4 个字节依次按位异或
  */
static void Uart_SendAngle(uint16_t angle)
{
	s_tx_buf[0] = 0xAA;                                                   /* 帧头 1 */
	s_tx_buf[1] = 0x55;                                                   /* 帧头 2 */
	s_tx_buf[2] = (uint8_t)(angle >> 8);                                  /* 角度高字节 */
	s_tx_buf[3] = (uint8_t)(angle & 0xFFu);                               /* 角度低字节 */
	s_tx_buf[4] = s_tx_buf[0] ^ s_tx_buf[1] ^ s_tx_buf[2] ^ s_tx_buf[3];  /* 异或校验 */
	HAL_UART_Transmit(&huart1, s_tx_buf, 5u, 10u);                        /* 阻塞发送 5 字节，超时 10ms */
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
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
	/* ADC 自校准：消除 ADC 内部偏移误差（上电执行一次） */
	HAL_ADCEx_Calibration_Start(&hadc1);
	/* 启动 ADC：连续转换模式，持续读取 PA0 上的电位器电压 */
	HAL_ADC_Start(&hadc1);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		/* 时间戳轮询：每 20ms 发送一帧，不使用 HAL_Delay 以免卡住主循环 */
		static uint32_t s_last = 0u;                    /* 上次发送时刻（静态变量，跨循环保持） */
		uint32_t now = HAL_GetTick();                   /* 当前时间，单位 ms */

		if((now - s_last) >= SEND_PERIOD_MS)            /* 用差值比较，避免 uint32 溢出 */
		{
			s_last = now;
			uint32_t raw = HAL_ADC_GetValue(&hadc1);                            /* 读取 ADC 原始值 0~4095 */
			Uart_SendAngle((uint16_t)(raw * ANGLE_MAX / ADC_FULL_SCALE));       /* 映射为角度并发送 */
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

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
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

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
