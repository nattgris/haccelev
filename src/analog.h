#ifndef SRC_ANALOG_H_
#define SRC_ANALOG_H_

#include <stdint.h>

struct analog_touch_data {
	uint16_t d;
	uint16_t x;
	uint16_t y;
};

/* Filtered control pilot voltage in mV, sampled in the middle of the high
 * (pos) and low (neg) half of the PWM period. */
struct analog_pilot_data {
	int16_t pos;
	int16_t neg;
};

const struct analog_touch_data *analog_get_touch(void);
struct analog_pilot_data analog_get_pilot(void);

/* Temperature in units of 0.1 degC. */
int16_t analog_get_temp(void);

/* Called every 10 ms from the ADC interrupt, synchronized to the pilot
 * sampling. Defined by the application. */
void analog_tick(void);

#endif /* SRC_ANALOG_H_ */
