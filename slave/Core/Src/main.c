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
/* ===== 任务二（下位机 / slave）参数：原宏定义改为普通变量 ===== */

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
/* =====================================================================
 * 任务二（下位机 / slave）：串口中断接收 -> 状态机解析 -> PWM 驱动舵机
 *   帧格式：0xAA 0x55 angleH angleL XOR（5 字节，115200 8N1）
 *   舵机 PWM：TIM2_CH2(PA1)，50Hz（周期 20ms），0.5~2.4ms 对应 0~180°
 * ===================================================================== */

/* 中断接收暂存：每次收到 1 个字节存到这里，再由回调函数取走 */
static uint8_t s_rx_byte;

/* 拼帧缓冲区：收满 5 字节即为一帧完整数据 */
static uint8_t s_frame[5];

/* 状态机状态：0=等帧头1，1=等帧头2，2~4=收数据字节 */
static uint8_t s_idx = 0;

/* 目标角度：中断里写入、主循环里读取，必须加 volatile 防止编译器优化 */
volatile uint16_t g_target_angle = 90;

/* 新帧标志：中断收到一帧有效数据后置 1，主循环处理完清 0 */
volatile uint8_t  g_new_frame    = 0u;   

/**
  * @brief  设置舵机角度：把 0~180° 线性映射成 PWM 比较值并写入 CCR2
  * @param  angle 目标角度，超过 180 自动限幅
  * @note   ccr = 500 + angle * (2400-500) / 180，对应 0.5~2.4ms 高电平
  */
static void Servo_SetAngle(uint16_t angle)
{
	if(angle > ANGLE_MAX) angle = ANGLE_MAX;     /* 限幅，防止非法数据把舵机顶到限位 */
	
	uint16_t ccr = (uint16_t)(SERVO_CCR_MIN + (uint32_t)angle * (SERVO_CCR_MAX - SERVO_CCR_MIN) / ANGLE_MAX);
	
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, ccr);   /* 写入比较寄存器，PA1 输出更新后的脉宽 */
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
	/* 启动 TIM2 通道 2 的 PWM 输出（PA1，50Hz） */
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
	/* 上电先让舵机回到中位 90° */
	Servo_SetAngle(90);
	/* 打开 USART1 中断接收：每收到 1 个字节触发一次回调 */
	HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);
  /* USER CODE END 2 */ 

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		/* 主循环：检查新帧标志；有则更新舵机并翻转 LED */
		if (g_new_frame)
		{
			g_new_frame = 0u;                            /* 清标志，避免同一帧被重复处理 */
			Servo_SetAngle(g_target_angle);              /* 角度 -> CCR -> 更新 PWM */
			HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);      /* 翻转 PC13 LED，指示收到一帧 */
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
/**
  * @brief  串口接收完成回调（HAL 每收到 1 个字节调用一次）
  * @param  huart 触发回调的串口句柄
  * @note   用状态机逐字节拼帧：
  *           状态 0：等帧头1（0xAA）
  *           状态 1：等帧头2（0x55），若又收到 0xAA 则留在状态 1（处理 AA AA 55）
  *           状态 2~4：依次收角度高字节、角度低字节、校验字节
  *           收满 5 字节后做异或校验，通过则更新目标角度并置新帧标志
  *         函数末尾必须重新调用 HAL_UART_Receive_IT（_IT 接收是一次性的）
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance != USART1) return;      /* 只处理 USART1 的中断 */
	
	uint8_t b = s_rx_byte;                      /* 取出刚收到的字节 */
	
	switch(s_idx)
	{
		case 0:
			s_frame[0] = b;
		  s_idx = (b == 0xAA) ? 1u : 0u;        /* 收到 0xAA 进入状态1，否则继续等帧头 */
		  break;
		
		case 1:
			s_frame[1] = b;
		  if      (b == 0x55)s_idx = 2u;        /* 帧头 55 匹配，开始收数据 */
		  else if (b == 0xAA)s_idx = 1u;        /* 又遇到 AA，当作新的帧头1 */
		  else               s_idx = 0u;        /* 其他数据，复位重新找帧头 */
		  break;
		
		default:
			s_frame[s_idx++] = b;               /* 存入当前字节，状态前进一格 */
		  if(s_idx >= 5u)                       /* 收满 5 字节，开始校验 */
			{
				uint8_t sum = s_frame[0] ^ s_frame[1] ^ s_frame[2] ^ s_frame[3];   /* 重算校验值 */
				if(sum == s_frame[4])           /* 校验通过，数据可信 */
				{
					uint16_t a = ((uint16_t)s_frame[2] << 8) | s_frame[3];      /* 拼回 16 位角度 */
					g_target_angle = (a > ANGLE_MAX) ? ANGLE_MAX : a;           /* 限幅后保存 */
					g_new_frame = 1u;           /* 置新帧标志，交给主循环更新舵机 */
				}
				s_idx = 0u;                     /* 无论校验是否通过都复位状态 */
			}
			break;
		}
	HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1);    /* 重新挂起接收，否则只能收到第一帧 */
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
