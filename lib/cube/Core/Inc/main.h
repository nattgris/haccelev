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
#define DISP_DB2_Pin GPIO_PIN_2
#define DISP_DB2_GPIO_Port GPIOE
#define DISP_DB3_Pin GPIO_PIN_3
#define DISP_DB3_GPIO_Port GPIOE
#define DSIP_DB4_Pin GPIO_PIN_4
#define DSIP_DB4_GPIO_Port GPIOE
#define DISP_DB5_Pin GPIO_PIN_5
#define DISP_DB5_GPIO_Port GPIOE
#define DISP_DB6_Pin GPIO_PIN_6
#define DISP_DB6_GPIO_Port GPIOE
#define CP_IN_Pin GPIO_PIN_0
#define CP_IN_GPIO_Port GPIOC
#define DP8_Pin GPIO_PIN_2
#define DP8_GPIO_Port GPIOC
#define CP_OUT_Pin GPIO_PIN_0
#define CP_OUT_GPIO_Port GPIOA
#define TOUCH_MEAS_X_Pin GPIO_PIN_0
#define TOUCH_MEAS_X_GPIO_Port GPIOB
#define TOUCH_MEAS_Y_Pin GPIO_PIN_1
#define TOUCH_MEAS_Y_GPIO_Port GPIOB
#define DISP_DB7_Pin GPIO_PIN_7
#define DISP_DB7_GPIO_Port GPIOE
#define DISP_nRESET_Pin GPIO_PIN_8
#define DISP_nRESET_GPIO_Port GPIOE
#define DISP_BACKLIGHT_Pin GPIO_PIN_9
#define DISP_BACKLIGHT_GPIO_Port GPIOE
#define DISP_nRD_Pin GPIO_PIN_10
#define DISP_nRD_GPIO_Port GPIOE
#define DISP_nWR_Pin GPIO_PIN_11
#define DISP_nWR_GPIO_Port GPIOE
#define DISP_DnC_Pin GPIO_PIN_12
#define DISP_DnC_GPIO_Port GPIOE
#define DISP_nCS_Pin GPIO_PIN_15
#define DISP_nCS_GPIO_Port GPIOE
#define Accessed_by_code_Pin GPIO_PIN_10
#define Accessed_by_code_GPIO_Port GPIOB
#define PE_CHECK_Pin GPIO_PIN_8
#define PE_CHECK_GPIO_Port GPIOD
#define PE_FAULT_Pin GPIO_PIN_9
#define PE_FAULT_GPIO_Port GPIOD
#define RCD_TRIP_Pin GPIO_PIN_13
#define RCD_TRIP_GPIO_Port GPIOD
#define RCD_TEST_Pin GPIO_PIN_14
#define RCD_TEST_GPIO_Port GPIOD
#define M90E26_WarnOut_Pin GPIO_PIN_8
#define M90E26_WarnOut_GPIO_Port GPIOC
#define M90E26_nCS_Pin GPIO_PIN_9
#define M90E26_nCS_GPIO_Port GPIOC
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
#define Controlled_by_code_Pin GPIO_PIN_5
#define Controlled_by_code_GPIO_Port GPIOB
#define TOUCH_CTRL_X_Pin GPIO_PIN_8
#define TOUCH_CTRL_X_GPIO_Port GPIOB
#define TOUCH_CTRL_Y_Pin GPIO_PIN_9
#define TOUCH_CTRL_Y_GPIO_Port GPIOB
#define DISP_DB0_Pin GPIO_PIN_0
#define DISP_DB0_GPIO_Port GPIOE
#define DISP_DB1_Pin GPIO_PIN_1
#define DISP_DB1_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */
/* PE_CHECK/PE_FAULT (PE line check) and RCD_TEST/RCD_TRIP (RCD self-test and
 * trip) belong to an optional protection module, found by disassembling the
 * original firmware. They are probably unused on this (older) hardware
 * revision, which has no such module. See doc/hardware.md. */
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
