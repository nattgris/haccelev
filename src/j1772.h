#ifndef SRC_J1772_H_
#define SRC_J1772_H_

#include <stdbool.h>
#include <stdint.h>

/* Hardware hooks, implemented in main.c. */
void relay_on(void);
void relay_off(void);
void set_pwm_duty_cycle(uint8_t percentage);

enum j1772_state {
	J1772_STARTUP,  /* Waiting for the pilot measurement to settle */
	J1772_A,        /* No vehicle connected */
	J1772_B1,       /* Vehicle connected, no PWM offered */
	J1772_B2,       /* Vehicle connected, PWM offered */
	J1772_C1,       /* Vehicle requests charging, no PWM offered, relay open */
	J1772_C2,       /* Charging: PWM offered, relay closed */
	J1772_STOPPING, /* PWM withdrawn while charging, waiting for the vehicle
	                   to stop drawing current before opening the relay */
	J1772_ERROR,    /* Latched error, relay open */
};

enum j1772_error {
	J1772_ERR_NONE,
	J1772_ERR_PILOT_D,       /* Ventilation requested (state D), not supported */
	J1772_ERR_PILOT_E,       /* Pilot shorted to PE (state E) */
	J1772_ERR_PILOT_INVALID, /* Pilot voltage outside all valid bands */
	J1772_ERR_DIODE,         /* Negative pilot half not at -12 V */
};

/* Run the state machine. Called every 10 ms from the ADC interrupt. */
void j1772_tick(void);

/* Settings, may be called from thread context at any time. */
void j1772_set_charge_enabled(bool enabled);
void j1772_set_charge_current_limit(uint16_t current_ma);

/* Status, may be called from thread context at any time. */
enum j1772_state j1772_get_state(void);
enum j1772_error j1772_get_error(void);
bool j1772_relay_closed(void);
/* The current offered on the pilot in mA, or 0 when no PWM is offered. */
uint16_t j1772_get_offered_current(void);

/* Clear a latched error. The error latches again if the cause remains. Errors
 * are also cleared automatically when the vehicle is disconnected. */
void j1772_clear_error(void);

#endif /* SRC_J1772_H_ */
