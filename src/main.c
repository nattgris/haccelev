#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "adc.h"
#include "gpio.h"
#include "i2c.h"
#include "rtc.h"
#include "spi.h"
#include "stm32f107xc.h"
#include "stm32f1xx_hal.h"
#include "tim.h"
#include "usart.h"
#include "usb_otg.h"
#include <string.h>
#include <stdbool.h>

void SystemClock_Config(void);

int main(void)
{
	//SystemInit();

	HAL_Init();
	SystemClock_Config();

	MX_ADC1_Init();
	MX_ADC2_Init();
	MX_GPIO_Init();
	MX_I2C1_Init();
	MX_RTC_Init();
	MX_SPI3_Init();
	MX_TIM2_Init();
	MX_USART2_UART_Init();
	MX_USB_OTG_FS_PCD_Init();

	/* Infinite loop */
	while (1) {
	}
}
