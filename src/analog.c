#include "analog.h"
#include <adc.h>
#include <tim.h>

static uint32_t adc_cp_in_pos;
static uint32_t adc_cp_in_neg;
static uint32_t adc_temp;
static uint32_t adc_touch_x;
static uint32_t adc_touch_y;
static uint32_t adc_touch_d;

static struct analog_touch_data adc_touch;
static struct analog_pilot_data adc_pilot;

uint32_t filter(uint32_t filter_val, uint32_t new_val, unsigned filter_shift)
{
	return new_val - (filter_val >> filter_shift) + filter_val;
}

void HAL_ADCEx_InjectedConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	static unsigned touch_state;
	static unsigned count;
	static uint32_t x_sum;
	static uint32_t y_sum;

	if ((TIM2->CR1 & TIM_CR1_DIR) != 0) {
		adc_cp_in_neg = filter(adc_cp_in_neg, HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1), 6);
	} else {
		adc_cp_in_pos = filter(adc_cp_in_pos, HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1), 6);
	}

	if (touch_state == 0) {
		uint32_t d = HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_2);
		if (d >= 3072) {
			TOUCH_CTRL_X_GPIO_Port->BSRR = TOUCH_CTRL_X_Pin;
			TOUCH_CTRL_Y_GPIO_Port->BRR = TOUCH_CTRL_Y_Pin;
			x_sum = 0;
			y_sum = 0;
			count = 0;
			touch_state = 1;
		}
	} else if (touch_state == 1) {
		x_sum += HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_1) << 4;
		TOUCH_CTRL_X_GPIO_Port->BRR = TOUCH_CTRL_X_Pin;
		TOUCH_CTRL_Y_GPIO_Port->BSRR = TOUCH_CTRL_Y_Pin;
		touch_state = 2;
	} else if (touch_state == 2) {
		y_sum += HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_2) << 4;
		TOUCH_CTRL_X_GPIO_Port->BRR = TOUCH_CTRL_X_Pin;
		TOUCH_CTRL_Y_GPIO_Port->BRR = TOUCH_CTRL_Y_Pin;
		touch_state = 3;
	} else if (touch_state == 3) {
		uint32_t d = HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_2);
		if (d < 2048) {
			adc_touch_d = 0;
			touch_state = 0;
		} else {
			if (++count >= 8) {
				adc_touch_d = 1;
				adc_touch_x = x_sum / count;
				adc_touch_y = y_sum / count;
				x_sum = 0;
				y_sum = 0;
				count = 0;
			}
			TOUCH_CTRL_X_GPIO_Port->BSRR = TOUCH_CTRL_X_Pin;
			TOUCH_CTRL_Y_GPIO_Port->BRR = TOUCH_CTRL_Y_Pin;
			touch_state = 1;
		}
	}

	adc_temp = filter(adc_temp, HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_2), 10);
}


const struct analog_touch_data *analog_get_touch(void)
{
	adc_touch.d = adc_touch_d;
	adc_touch.x = adc_touch_x;
	adc_touch.y = adc_touch_y;
	return &adc_touch;
}

const struct analog_pilot_data *analog_get_pilot(void)
{
	adc_pilot.pos = ((int32_t)(adc_cp_in_pos >> 2) - 32768) * 411 / 1000;
	adc_pilot.neg = ((int32_t)(adc_cp_in_neg >> 2) - 32768) * 411 / 1000;
	return &adc_pilot;
}

int16_t analog_get_temp(void)
{
	return adc_temp * 330 / (4096 << 6) - 678;
}
