#ifndef SRC_METER_H_
#define SRC_METER_H_

#include <stdbool.h>
#include <stdint.h>

int meter_init(void);

/* Get the measured RMS voltage in V/100. */
uint16_t meter_get_urms(void);

/* Get the measured RMS current in mA. */
uint16_t meter_get_irms(void);

/* Get the measured mean active power in W. */
int16_t meter_get_power(void);

/* Get the accumulated forward energy in units of 0.1 pulse, 3200 pulses/kWh
 * with the current calibration. */
uint64_t meter_get_energy_consumed(void);

/* Read the SysStatus register. */
uint16_t meter_get_status(void);

/* True if an SPI transfer has failed since meter_init() or the last
 * meter_clear_error(). */
bool meter_get_error(void);
void meter_clear_error(void);

#endif /* SRC_METER_H_ */
