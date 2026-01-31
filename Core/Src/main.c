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
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "DHT22.h"
#include "i2c_lcd.h"
#include <stdio.h>
#include <string.h>
#include "queue.h"
#include "semphr.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define ADC_DRY  3910  // Giá trị khi đất khô (0%)
#define ADC_WET  1800  // Giá trị khi đất ướt (100%)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim4;

UART_HandleTypeDef huart1;

/* Definitions for Task_ADC */
osThreadId_t Task_ADCHandle;
const osThreadAttr_t Task_ADC_attributes = {
  .name = "Task_ADC",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Task_DHT */
osThreadId_t Task_DHTHandle;
const osThreadAttr_t Task_DHT_attributes = {
  .name = "Task_DHT",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Task_LCD */
osThreadId_t Task_LCDHandle;
const osThreadAttr_t Task_LCD_attributes = {
  .name = "Task_LCD",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Task_UART */
osThreadId_t Task_UARTHandle;
const osThreadAttr_t Task_UART_attributes = {
  .name = "Task_UART",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Task_ISR */
osThreadId_t Task_ISRHandle;
const osThreadAttr_t Task_ISR_attributes = {
  .name = "Task_ISR",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* USER CODE BEGIN PV */
//Tạo Mailbox
QueueHandle_t xMailboxTemp;
QueueHandle_t xMailboxHum;

//Mutex cho UART
SemaphoreHandle_t xMutexUart;

DHT22_HandleTypeDef dhtSensor;
DHT22_Data_t dhtData;

//Chu kì thực hiện Task
uint16_t period_DHT = 3000;
uint16_t period_ADC = 2000;
uint16_t period_LCD = 4000;
uint16_t period_UART = 4000;

uint32_t t1_in, t1_out, t2_in, t2_out, t3_in, t3_out, t4_in, t4_out, t5_in, t5_out, t6_in, t6_out;
// Biến cho UART
#define RX_BUFFER_SIZE 64
uint8_t rx_buffer[RX_BUFFER_SIZE];
uint8_t rx_byte_temp;
uint8_t rx_indx = 0;
extern osThreadId_t Task_UARTHandle;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM4_Init(void);
static void MX_USART1_UART_Init(void);
void StartTaskADC(void *argument);
void StartTaskDHT(void *argument);
void StartTaskLCD(void *argument);
void StartTaskUART(void *argument);
void StartTask_ISR(void *argument);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_I2C1_Init();
  MX_TIM4_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  dhtSensor.htim = &htim4;
  dhtSensor.GPIOx = DHT_GPIO_Port;
  dhtSensor.GPIO_Pin = DHT_Pin;

  HAL_TIM_Base_Start(&htim4);

  lcd_init();
  lcd_put_cur(0, 0);
  lcd_send_string("Round Robin...");
  HAL_Delay(1000);
  lcd_clear();

  HAL_ADCEx_Calibration_Start(&hadc1);

  xMailboxTemp = xQueueCreate(1, sizeof(float));
  xMailboxHum  = xQueueCreate(1, sizeof(float));

  float default_val = 0.0f;
  xQueueOverwrite(xMailboxTemp, &default_val);
  xQueueOverwrite(xMailboxHum, &default_val);

  xMutexUart = xSemaphoreCreateMutex();
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Task_ADC */
  Task_ADCHandle = osThreadNew(StartTaskADC, NULL, &Task_ADC_attributes);

  /* creation of Task_DHT */
  Task_DHTHandle = osThreadNew(StartTaskDHT, NULL, &Task_DHT_attributes);

  /* creation of Task_LCD */
  Task_LCDHandle = osThreadNew(StartTaskLCD, NULL, &Task_LCD_attributes);

  /* creation of Task_UART */
  Task_UARTHandle = osThreadNew(StartTaskUART, NULL, &Task_UART_attributes);

  /* creation of Task_ISR */
  Task_ISRHandle = osThreadNew(StartTask_ISR, NULL, &Task_ISR_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_71CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 71;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 65535;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 9600;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DHT_GPIO_Port, DHT_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : DHT_Pin */
  GPIO_InitStruct.Pin = DHT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DHT_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	t6_in = osKernelGetTickCount();
  if(huart->Instance == USART1)
  {
	  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if(rx_indx < RX_BUFFER_SIZE - 1)
    {
        rx_buffer[rx_indx++] = rx_byte_temp;
    }

    if(rx_byte_temp == '\n')
    {

        rx_buffer[rx_indx - 1] = '\0';
        vTaskNotifyGiveFromISR(Task_ISRHandle, &xHigherPriorityTaskWoken);
    }

    HAL_UART_Receive_IT(&huart1, &rx_byte_temp, 1);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
  }
  t6_out = osKernelGetTickCount();
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART1)
    {
        HAL_UART_Receive_IT(&huart1, &rx_byte_temp, 1);
    }
}
/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartTaskADC */
/**
  * @brief  Function implementing the Task_ADC thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartTaskADC */
void StartTaskADC(void *argument)
{
  /* USER CODE BEGIN 5 */
	uint32_t tick = osKernelGetTickCount();
	float humidity = 0.0f; // Biến cục bộ
	uint32_t adc = 0;
  /* Infinite loop */
  for(;;)
  {
	  t1_in = osKernelGetTickCount();
	tick += period_ADC;

	HAL_ADC_Start(&hadc1);
	if(HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
	{
	  adc = HAL_ADC_GetValue(&hadc1);
	}

	// Tính toán độ ẩm
	float tu_so = (float)adc - (float)ADC_DRY;
	float mau_so = (float)ADC_WET - (float)ADC_DRY;
	humidity = (tu_so / mau_so) * 100.0f;

	// Kẹp giá trị trong khoảng 0-100
	if (humidity > 100.0f) humidity = 100.0f;
	if (humidity < 0.0f) humidity = 0.0f;

	xQueueOverwrite(xMailboxHum, &humidity);

	t1_out = osKernelGetTickCount();
	osDelayUntil(tick);
  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_StartTaskDHT */
/**
* @brief Function implementing the Task_DHT thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskDHT */
void StartTaskDHT(void *argument)
{
  /* USER CODE BEGIN StartTaskDHT */
	uint32_t tick = osKernelGetTickCount();
	float temperature = 0.0f, error= -999.0f;;
  /* Infinite loop */
  for(;;)
  {
	t2_in = osKernelGetTickCount();
	tick += period_DHT;
	if(DHT22_Read(&dhtSensor, &dhtData) == 0)
	{
		temperature = dhtData.Temperature;
		xQueueOverwrite(xMailboxTemp, &temperature);
	}
	else
	{
		xQueueOverwrite(xMailboxTemp, &error);
	}

	t2_out = osKernelGetTickCount();
	osDelayUntil(tick);
  }
  /* USER CODE END StartTaskDHT */
}

/* USER CODE BEGIN Header_StartTaskLCD */
/**
* @brief Function implementing the Task_LCD thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskLCD */
void StartTaskLCD(void *argument)
{
  /* USER CODE BEGIN StartTaskLCD */
  char lcd_buf[16];
  uint32_t tick = osKernelGetTickCount();
  float temp = 0.0f;
  float hum = 0.0f;
  /* Infinite loop */
  for(;;)
  {
	  t3_in = osKernelGetTickCount();
	  tick += period_LCD;

	  xQueuePeek(xMailboxTemp, &temp, 0);
	  xQueuePeek(xMailboxHum, &hum, 0);

	  lcd_put_cur(0, 0);
	  sprintf(lcd_buf, "Temp: %.1f  ", temp);
	  lcd_send_string(lcd_buf);

	  lcd_put_cur(1, 0);
	  sprintf(lcd_buf, "Soil: %.1f%%    ", hum);
	  lcd_send_string(lcd_buf);

	  t3_out = osKernelGetTickCount();
	  osDelayUntil(tick);
  }
  /* USER CODE END StartTaskLCD */
}

/* USER CODE BEGIN Header_StartTaskUART */
/**
* @brief Function implementing the Task_UART thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskUART */
void StartTaskUART(void *argument)
{
  /* USER CODE BEGIN StartTaskUART */
	char str_buff[64];
	uint32_t tick = osKernelGetTickCount();
	float temp = 0.0f;
	float hum = 0.0f;
	HAL_UART_Receive_IT(&huart1, &rx_byte_temp, 1);
  /* Infinite loop */
  for(;;)
  {
	t4_in = osKernelGetTickCount();
	tick+= period_UART;

	xQueuePeek(xMailboxTemp, &temp, 0);
	xQueuePeek(xMailboxHum, &hum, 0);

	sprintf(str_buff, "Temp: %.1f Soil: %.1f%%\r\n", temp, hum);

	if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
	    {
	        HAL_UART_Transmit(&huart1, (uint8_t*)str_buff, strlen(str_buff), 100);
	        xSemaphoreGive(xMutexUart);
	    }
	t4_out = osKernelGetTickCount();
    osDelayUntil(tick);
  }
  /* USER CODE END StartTaskUART */
}

/* USER CODE BEGIN Header_StartTask_ISR */
/**
* @brief Function implementing the Task_ISR thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask_ISR */
void StartTask_ISR(void *argument)
{
  /* USER CODE BEGIN StartTask_ISR */
	char target[10];
	int val;
  /* Infinite loop */
  for(;;)
  {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);// Chờ tín hiệu

    t5_in = osKernelGetTickCount();
    if (strstr((char*)rx_buffer, "SET_PERIOD") != NULL)
        {
			if (sscanf((char*)rx_buffer, "SET_PERIOD:%[^:]:%d", target, &val) == 2)
			{
				if(strcmp(target, "DHT") == 0)
				{
					period_DHT = (uint16_t)val;
					if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
					{
						HAL_UART_Transmit(&huart1, (uint8_t*)"DHT DONE\n", 9, 100);
						xSemaphoreGive(xMutexUart);
					}
				}
				else if(strcmp(target, "ADC") == 0)
				{
					period_ADC = (uint16_t)val;
					if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
					{
						HAL_UART_Transmit(&huart1, (uint8_t*)"ADC DONE\n", 9, 100);
						xSemaphoreGive(xMutexUart);
					}
				}
				else if(strcmp(target, "LCD") == 0)
				{
					period_LCD = (uint16_t)val;
					if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
					{
						HAL_UART_Transmit(&huart1, (uint8_t*)"LCD DONE\n", 9, 100);
						xSemaphoreGive(xMutexUart);
					}
				}
				else if(strcmp(target, "UART") == 0)
				{
					period_UART = (uint16_t)val;
					if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
					{
						HAL_UART_Transmit(&huart1, (uint8_t*)"UART DONE\n", 10, 100);
						xSemaphoreGive(xMutexUart);
					}
				}
				else
				{
					if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
					{
						HAL_UART_Transmit(&huart1, (uint8_t*)"INVALID\n", 8, 100);
						xSemaphoreGive(xMutexUart);
					}
				}
			}
        }
    else
    {
    	if(xSemaphoreTake(xMutexUart, 100) == pdTRUE)
		{
			HAL_UART_Transmit(&huart1, (uint8_t*)"INVALID\n", 8, 100);
			xSemaphoreGive(xMutexUart);
		}
	}

	taskENTER_CRITICAL();
	memset(rx_buffer, 0, RX_BUFFER_SIZE);
	rx_indx = 0;
	taskEXIT_CRITICAL();
    t5_out = osKernelGetTickCount();
  }
  /* USER CODE END StartTask_ISR */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM2 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM2)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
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
