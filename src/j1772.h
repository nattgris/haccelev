#ifndef SRC_J1772_H_
#define SRC_J1772_H_

#include <stdbool.h>

void relay_on(void);
void relay_off(void);
void set_pwm_duty_cycle(uint8_t percentage);

void j1772_state_update(void);
void j1772_set_charge_enabled(bool enabled);
void j1772_set_charge_current_limit(uint16_t current);

#endif /* SRC_J1772_H_ */
