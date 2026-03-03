#include "adc.h"
#include "analog.h"
#include "display.h"
#include "meter.h"
#include "gpio.h"
#include "i2c.h"
#include "j1772.h"
#include "rtc.h"
#include "spi.h"
#include "tim.h"
#include "ui.h"
#include "usart.h"
#include "usb_otg.h"
#include <stdint.h>

void SystemClock_Config(void);

void my_hardware_init(void)
{
	SystemInit();

	HAL_Init();
	SystemClock_Config();

	MX_GPIO_Init();
	MX_ADC1_Init();
	MX_ADC2_Init();
	MX_TIM2_Init();
	MX_RTC_Init();
	MX_SPI3_Init();
	MX_I2C1_Init();
	MX_USART2_UART_Init();
	MX_USB_OTG_FS_PCD_Init();

	if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_Calibration_Start(&hadc2) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_InjectedStart(&hadc2) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_InjectedStart_IT(&hadc1) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK) {
		Error_Handler();
	}
}

void relay_on(void)
{
	HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_SET);
}

void relay_off(void)
{
	HAL_GPIO_WritePin(RELAY_GPIO_Port, RELAY_Pin, GPIO_PIN_RESET);
}

void fan_on(void)
{
	HAL_GPIO_WritePin(FAN_GPIO_Port, FAN_Pin, GPIO_PIN_SET);
}

void fan_off(void)
{
	HAL_GPIO_WritePin(FAN_GPIO_Port, FAN_Pin, GPIO_PIN_RESET);
}

void set_pwm_duty_cycle(uint8_t percentage)
{
	htim2.Instance->CCR1 = 36000 * percentage / 100;
}

int main(void)
{
	my_hardware_init();

	meter_init();
	display_init();
	ui_create();

	/*Execute the LVGL-related tasks in a loop*/
	while (1) {
		j1772_state_update();
		ui_update();
		display_handler();
		HAL_Delay(5); /*Wait a little to let the system breathe*/

		int16_t temp = analog_get_temp();
		if (temp > 500) {
			fan_on();
		} else if (temp < 400) {
			fan_off();
		}
	}
}
