#include "analog.h"
#include <adc.h>
#include <tim.h>

/* Pilot filter time constant: 2^PILOT_FILTER_SHIFT samples at 1 kHz per
 * half-period, i.e. 16 ms. Short enough to detect C->B well within 100 ms. */
#define PILOT_FILTER_SHIFT 4

/* The ADC injected conversion runs at 2 kHz (TIM2 update at both top and
 * bottom of the center-aligned count). */
#define TICK_DIVIDER 20 /* 2 kHz / 20 = 100 Hz control tick */

/* Written from the ADC interrupt, read from thread context. */
static volatile uint32_t adc_cp_in_pos;
static volatile uint32_t adc_cp_in_neg;
static volatile uint32_t adc_temp;
static volatile uint32_t adc_touch_x;
static volatile uint32_t adc_touch_y;
static volatile uint32_t adc_touch_d;


static uint32_t filter(uint32_t filter_val, uint32_t new_val, unsigned filter_shift)
{
	return new_val - (filter_val >> filter_shift) + filter_val;
}

void HAL_ADCEx_InjectedConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	static unsigned touch_state;
	static unsigned count;
	static uint32_t x_sum;
	static uint32_t y_sum;
	static unsigned tick_count;

	if ((TIM2->CR1 & TIM_CR1_DIR) != 0) {
		adc_cp_in_neg = filter(adc_cp_in_neg, HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1), PILOT_FILTER_SHIFT);
	} else {
		adc_cp_in_pos = filter(adc_cp_in_pos, HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1), PILOT_FILTER_SHIFT);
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

	if (++tick_count >= TICK_DIVIDER) {
		tick_count = 0;
		analog_tick();
	}
}


struct analog_touch_data analog_get_touch(void)
{
	/* Mask interrupts so that the three values come from the same sample. */
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	struct analog_touch_data touch = {
		.d = adc_touch_d,
		.x = adc_touch_x,
		.y = adc_touch_y,
	};
	__set_PRIMASK(primask);
	return touch;
}

/* Pilot calibration, fitted to multimeter measurements of the steady levels
 * on one board (A, B1, C1 and CP shorted, within 5 mV; the -12 V low half
 * agrees with the scope within 0.05 V). The nominal scale was 0.411 mV per
 * count with 0 V at mid-scale; the measured gain is about 4 % lower and 0 V
 * is about 0.46 V below mid-scale, probably resistor and Vref tolerances. */
#define PILOT_SCALE_NUM 3953  /* mV per 16-bit count, times 10000 */
#define PILOT_OFFSET_MV 460

static int16_t pilot_to_mv(uint32_t filtered)
{
	/* Scale the filtered 12-bit value to 16 bits, centred on mid-scale. */
	_Static_assert(PILOT_FILTER_SHIFT >= 4, "scaling assumes shift >= 4");
	int32_t v = (int32_t)(filtered >> (12 + PILOT_FILTER_SHIFT - 16)) - 32768;
	return v * PILOT_SCALE_NUM / 10000 + PILOT_OFFSET_MV;
}

struct analog_pilot_data analog_get_pilot(void)
{
	struct analog_pilot_data pilot = {
		.pos = pilot_to_mv(adc_cp_in_pos),
		.neg = pilot_to_mv(adc_cp_in_neg),
	};
	return pilot;
}

int16_t analog_get_temp(void)
{
	return adc_temp * 330 / (4096 << 6) - 678;
}
