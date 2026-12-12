/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define BLE_Conn_nRF_Pin GPIO_PIN_13
#define BLE_Conn_nRF_GPIO_Port GPIOC
#define BLE_Conn_nRF_EXTI_IRQn EXTI15_10_IRQn
#define M1_IN1_Pin GPIO_PIN_0
#define M1_IN1_GPIO_Port GPIOC
#define M1_IN2_Pin GPIO_PIN_1
#define M1_IN2_GPIO_Port GPIOC
#define M4_Encoder_1B_Pin GPIO_PIN_2
#define M4_Encoder_1B_GPIO_Port GPIOC
#define M2_IN2_Pin GPIO_PIN_3
#define M2_IN2_GPIO_Port GPIOC
#define M1_Encoder_1A_Pin GPIO_PIN_0
#define M1_Encoder_1A_GPIO_Port GPIOA
#define M1_Encoder_1B_Pin GPIO_PIN_1
#define M1_Encoder_1B_GPIO_Port GPIOA
#define Red_Pin GPIO_PIN_2
#define Red_GPIO_Port GPIOA
#define Green_Pin GPIO_PIN_3
#define Green_GPIO_Port GPIOA
#define M2_Encoder_1B_Pin GPIO_PIN_4
#define M2_Encoder_1B_GPIO_Port GPIOA
#define SCLK_Pin GPIO_PIN_5
#define SCLK_GPIO_Port GPIOA
#define MISO_Pin GPIO_PIN_6
#define MISO_GPIO_Port GPIOA
#define MOSI_Pin GPIO_PIN_7
#define MOSI_GPIO_Port GPIOA
#define nSLEEP1_Pin GPIO_PIN_4
#define nSLEEP1_GPIO_Port GPIOC
#define nFAULT1_Pin GPIO_PIN_5
#define nFAULT1_GPIO_Port GPIOC
#define nFAULT1_EXTI_IRQn EXTI9_5_IRQn
#define nSLEEP2_Pin GPIO_PIN_0
#define nSLEEP2_GPIO_Port GPIOB
#define IMU_INT2_Pin GPIO_PIN_1
#define IMU_INT2_GPIO_Port GPIOB
#define IMU_INT2_EXTI_IRQn EXTI1_IRQn
#define M4_Encoder_1A_Pin GPIO_PIN_2
#define M4_Encoder_1A_GPIO_Port GPIOB
#define nFAULT2_Pin GPIO_PIN_10
#define nFAULT2_GPIO_Port GPIOB
#define nFAULT2_EXTI_IRQn EXTI15_10_IRQn
#define nFAULT3_Pin GPIO_PIN_11
#define nFAULT3_GPIO_Port GPIOB
#define nFAULT3_EXTI_IRQn EXTI15_10_IRQn
#define Batt_monitor_Pin GPIO_PIN_12
#define Batt_monitor_GPIO_Port GPIOB
#define nSLEEP3_Pin GPIO_PIN_14
#define nSLEEP3_GPIO_Port GPIOB
#define nSLEEP4_Pin GPIO_PIN_15
#define nSLEEP4_GPIO_Port GPIOB
#define M3_IN1_Pin GPIO_PIN_6
#define M3_IN1_GPIO_Port GPIOC
#define M3_IN2_Pin GPIO_PIN_7
#define M3_IN2_GPIO_Port GPIOC
#define M4_IN1_Pin GPIO_PIN_8
#define M4_IN1_GPIO_Port GPIOC
#define M4_IN2_Pin GPIO_PIN_9
#define M4_IN2_GPIO_Port GPIOC
#define CS_Pin GPIO_PIN_8
#define CS_GPIO_Port GPIOA
#define Yellow_Pin GPIO_PIN_9
#define Yellow_GPIO_Port GPIOA
#define M2_IN1_Pin GPIO_PIN_10
#define M2_IN1_GPIO_Port GPIOA
#define M3_Encoder_1A_Pin GPIO_PIN_11
#define M3_Encoder_1A_GPIO_Port GPIOA
#define M3_Encoder_1B_Pin GPIO_PIN_12
#define M3_Encoder_1B_GPIO_Port GPIOA
#define UART_TX_Pin GPIO_PIN_10
#define UART_TX_GPIO_Port GPIOC
#define UART_RX_Pin GPIO_PIN_11
#define UART_RX_GPIO_Port GPIOC
#define IMU_INT1_Pin GPIO_PIN_3
#define IMU_INT1_GPIO_Port GPIOB
#define IMU_INT1_EXTI_IRQn EXTI3_IRQn
#define M2_Encoder_1A_Pin GPIO_PIN_4
#define M2_Encoder_1A_GPIO_Port GPIOB
#define Orange_Pin GPIO_PIN_5
#define Orange_GPIO_Port GPIOB
#define Blue_Pin GPIO_PIN_6
#define Blue_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
