#ifndef SRC_PROTECT_H_
#define SRC_PROTECT_H_

#include <stdbool.h>
#include <stdint.h>

/* Period in ms at which protect_update() is to be called. */
#define PROTECT_PERIOD_MS 100

struct protect_measurements {
	uint16_t urms_cv;  /* RMS voltage in V/100 */
	uint16_t irms_ma;  /* RMS current in mA */
	int16_t power_w;   /* Mean active power in W */
	uint64_t energy;   /* Forward energy in 0.1 pulse, 3200 pulses/kWh */
	int16_t temp_dc;   /* Temperature in 0.1 degC */
	bool meter_ok;     /* False if the meter has failed */
};

/* meter_ok: result of the meter initialization. If false, charging is
 * blocked until the next reset. */
void protect_init(bool meter_ok);

/* Sample the meter and temperature, run all checks and control the fan.
 * Call every PROTECT_PERIOD_MS from thread context. */
void protect_update(void);

/* The values sampled by the last protect_update(). */
const struct protect_measurements *protect_get_measurements(void);

#endif /* SRC_PROTECT_H_ */
