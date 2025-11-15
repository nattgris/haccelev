/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "stm32f1xx_hal.h"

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

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define DP18_Pin GPIO_PIN_2
#define DP18_GPIO_Port GPIOE
#define DP17_Pin GPIO_PIN_3
#define DP17_GPIO_Port GPIOE
#define DP16_Pin GPIO_PIN_4
#define DP16_GPIO_Port GPIOE
#define DP15_Pin GPIO_PIN_5
#define DP15_GPIO_Port GPIOE
#define DP14_Pin GPIO_PIN_6
#define DP14_GPIO_Port GPIOE
#define CP_IN_Pin GPIO_PIN_0
#define CP_IN_GPIO_Port GPIOC
#define DP8_Pin GPIO_PIN_2
#define DP8_GPIO_Port GPIOC
#define CP_OUT_Pin GPIO_PIN_0
#define CP_OUT_GPIO_Port GPIOA
#define DP13_Pin GPIO_PIN_0
#define DP13_GPIO_Port GPIOB
#define DP12_Pin GPIO_PIN_1
#define DP12_GPIO_Port GPIOB
#define DP11_Pin GPIO_PIN_7
#define DP11_GPIO_Port GPIOE
#define DP10_Pin GPIO_PIN_8
#define DP10_GPIO_Port GPIOE
#define DP9_Pin GPIO_PIN_9
#define DP9_GPIO_Port GPIOE
#define DP7_Pin GPIO_PIN_10
#define DP7_GPIO_Port GPIOE
#define DP5_Pin GPIO_PIN_11
#define DP5_GPIO_Port GPIOE
#define DP3_Pin GPIO_PIN_12
#define DP3_GPIO_Port GPIOE
#define DP1_Pin GPIO_PIN_15
#define DP1_GPIO_Port GPIOE
#define M90E26_WarnOut_Pin GPIO_PIN_8
#define M90E26_WarnOut_GPIO_Port GPIOC
#define M90E26_CS__Pin GPIO_PIN_9
#define M90E26_CS__GPIO_Port GPIOC
#define M90E26_SCLK_Pin GPIO_PIN_10
#define M90E26_SCLK_GPIO_Port GPIOC
#define M90E26_MISO_Pin GPIO_PIN_11
#define M90E26_MISO_GPIO_Port GPIOC
#define M90E26_MOSI_Pin GPIO_PIN_12
#define M90E26_MOSI_GPIO_Port GPIOC
#define FAN_Pin GPIO_PIN_0
#define FAN_GPIO_Port GPIOD
#define RELAY_Pin GPIO_PIN_1
#define RELAY_GPIO_Port GPIOD
#define DP25_Pin GPIO_PIN_8
#define DP25_GPIO_Port GPIOB
#define DP23_Pin GPIO_PIN_9
#define DP23_GPIO_Port GPIOB
#define DP21_Pin GPIO_PIN_0
#define DP21_GPIO_Port GPIOE
#define DP19_Pin GPIO_PIN_1
#define DP19_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
