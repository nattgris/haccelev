#ifndef SRC_ANALOG_H_
#define SRC_ANALOG_H_

#include <stdint.h>

struct analog_touch_data {
	uint16_t d;
	uint16_t x;
	uint16_t y;
};

struct analog_pilot_data {
	int16_t pos;
	int16_t neg;
};

const struct analog_touch_data *analog_get_touch(void);
const struct analog_pilot_data *analog_get_pilot(void);
int16_t analog_get_temp(void);

#endif /* SRC_ANALOG_H_ */
