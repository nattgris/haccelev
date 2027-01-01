#include "adc.h"
#include "analog.h"
#include "data.h"
#include "display.h"
#include "meter.h"
#include "protect.h"
#include "gpio.h"
#include "i2c.h"
#include "j1772.h"
#include "link_port.h"
#include "reboot.h"
#include "rtc.h"
#include "settings.h"
#include "spi.h"
#include "tim.h"
#include "ui.h"
#include "usart.h"
#include "usb_otg.h"
#include <stdbool.h>
#include <stdint.h>

void SystemClock_Config(void);

void my_hardware_init(void)
{
	SystemInit();

	HAL_Init();
	SystemClock_Config();

	MX_GPIO_Init();
	/* CubeMX initializes the meter chip select low; deselect it at once. */
	HAL_GPIO_WritePin(M90E26_nCS_GPIO_Port, M90E26_nCS_Pin, GPIO_PIN_SET);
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

void set_pwm_duty_cycle(uint16_t permille)
{
	if (permille >= 1000) {
		/* A compare value above the auto-reload value holds the output high
		 * for the whole period, without a glitch at the top. */
		htim2.Instance->CCR1 = htim2.Instance->ARR + 1;
	} else {
		htim2.Instance->CCR1 = htim2.Instance->ARR * permille / 1000;
	}
}

static volatile uint32_t control_ticks;

/* Control tick, every 10 ms from the ADC interrupt. */
void analog_tick(void)
{
	j1772_tick();
	control_ticks++;
}

/* Independent watchdog with a timeout of about 1 s (LSI 40 kHz / 32 / 1250;
 * the LSI frequency varies between 30 and 60 kHz). It cannot be stopped once
 * started, except by a reset. */
static void watchdog_start(void)
{
	DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP; /* Stop while halted in debug */
	IWDG->KR = 0x5555; /* Unlock PR and RLR */
	IWDG->PR = 3;      /* Divide by 32 */
	IWDG->RLR = 1250 - 1;
	IWDG->KR = 0xAAAA; /* Reload */
	IWDG->KR = 0xCCCC; /* Start */
}

static void watchdog_feed(void)
{
	IWDG->KR = 0xAAAA;
}

int main(void)
{
	my_hardware_init();

	protect_init(meter_init() == 0);
	display_init();
	data_init();
	ui_create();
	link_port_init();

	watchdog_start();

	uint32_t last_protect = HAL_GetTick();
	uint32_t last_control_ticks = control_ticks;
	bool protect_ran = false;

	while (1) {
		if (HAL_GetTick() - last_protect >= PROTECT_PERIOD_MS) {
			/* Keep a steady period rather than adding the time of
			 * a loop pass to each one; after a long stall, start
			 * over instead of catching up. */
			last_protect += PROTECT_PERIOD_MS;
			if (HAL_GetTick() - last_protect >= PROTECT_PERIOD_MS) {
				last_protect = HAL_GetTick();
			}
			protect_update();
			data_update();
			protect_ran = true;
		}

		settings_poll();
		link_port_poll();
		reboot_poll();

		display_handler();

		/* Feed the watchdog only when both the control tick (interrupt) and
		 * the protection checks (main loop) are running. */
		uint32_t ticks = control_ticks;
		if (protect_ran && ticks != last_control_ticks) {
			watchdog_feed();
			protect_ran = false;
			last_control_ticks = ticks;
		}

		HAL_Delay(5); /* Let the system breathe */
	}
}
