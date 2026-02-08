#ifndef SRC_METER_H_
#define SRC_METER_H_

#include <stdint.h>

int meter_init(void);

/* Get the measured RMS voltage in V/100. */
uint16_t meter_get_urms(void);

/* Get the measured RMS current in mA. */
uint16_t meter_get_irms(void);

/* Get the measured mean active power in W. */
uint16_t meter_get_power(void);

/* Get the metered forward energy in ...pulses/10..? */
uint64_t meter_get_energy_consumed(void);

#endif /* SRC_METER_H_ */
