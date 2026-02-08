/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   This file provides code for the configuration
  *          of all used GPIO pins.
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
#include "gpio.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure GPIO                                                             */
/*----------------------------------------------------------------------------*/
/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/** Configure pins as
        * Analog
        * Input
        * Output
        * EVENT_OUT
        * EXTI
        * Free pins are configured automatically as Analog (this feature is enabled through
        * the Code Generation settings)
*/
void MX_GPIO_Init(void)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, DISP_DB2_Pin|DISP_DB3_Pin|DSIP_DB4_Pin|DISP_DB5_Pin
                          |DISP_DB6_Pin|DISP_DB7_Pin|DISP_nRESET_Pin|DISP_BACKLIGHT_Pin
                          |DISP_nRD_Pin|DISP_nWR_Pin|DISP_DnC_Pin|DISP_nCS_Pin
                          |DISP_DB0_Pin|DISP_DB1_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, Controlled_by_code_Pin|Controlled_by_codeD14_Pin|FAN_Pin|RELAY_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(M90E26_nCS_GPIO_Port, M90E26_nCS_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, Controlled_by_codeB5_Pin|TOUCH_CTRL_X_Pin|TOUCH_CTRL_Y_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : DISP_DB2_Pin DISP_DB3_Pin DSIP_DB4_Pin DISP_DB5_Pin
                           DISP_DB6_Pin DISP_DB7_Pin DISP_nRESET_Pin DISP_BACKLIGHT_Pin
                           DISP_nRD_Pin DISP_nWR_Pin DISP_DnC_Pin DISP_nCS_Pin
                           DISP_DB0_Pin DISP_DB1_Pin */
  GPIO_InitStruct.Pin = DISP_DB2_Pin|DISP_DB3_Pin|DSIP_DB4_Pin|DISP_DB5_Pin
                          |DISP_DB6_Pin|DISP_DB7_Pin|DISP_nRESET_Pin|DISP_BACKLIGHT_Pin
                          |DISP_nRD_Pin|DISP_nWR_Pin|DISP_DnC_Pin|DISP_nCS_Pin
                          |DISP_DB0_Pin|DISP_DB1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : PC13 PC1 PC3 PC4
                           PC5 PC6 PC7 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_1|GPIO_PIN_3|GPIO_PIN_4
                          |GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PA1 PA5 PA6 PA7
                           PA8 PA10 */
  GPIO_InitStruct.Pin = GPIO_PIN_1|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7
                          |GPIO_PIN_8|GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB2 PB11 PB12 PB13
                           PB14 PB15 PB4 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_11|GPIO_PIN_12|GPIO_PIN_13
                          |GPIO_PIN_14|GPIO_PIN_15|GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PE13 PE14 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : Accessed_by_code_Pin */
  GPIO_InitStruct.Pin = Accessed_by_code_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(Accessed_by_code_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : Controlled_by_code_Pin Controlled_by_codeD14_Pin FAN_Pin RELAY_Pin */
  GPIO_InitStruct.Pin = Controlled_by_code_Pin|Controlled_by_codeD14_Pin|FAN_Pin|RELAY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : PD9 PD10 PD11 PD12
                           PD15 PD2 PD3 PD4
                           PD5 PD6 PD7 */
  GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11|GPIO_PIN_12
                          |GPIO_PIN_15|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4
                          |GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : Accessed_by_codeD13_Pin */
  GPIO_InitStruct.Pin = Accessed_by_codeD13_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(Accessed_by_codeD13_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : M90E26_WarnOut_Pin */
  GPIO_InitStruct.Pin = M90E26_WarnOut_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(M90E26_WarnOut_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : M90E26_nCS_Pin */
  GPIO_InitStruct.Pin = M90E26_nCS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(M90E26_nCS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : Controlled_by_codeB5_Pin TOUCH_CTRL_X_Pin TOUCH_CTRL_Y_Pin */
  GPIO_InitStruct.Pin = Controlled_by_codeB5_Pin|TOUCH_CTRL_X_Pin|TOUCH_CTRL_Y_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
