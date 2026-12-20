#ifndef SRC_J1772_H_
#define SRC_J1772_H_

#include <stdbool.h>
#include <stdint.h>

/* Hardware hooks, implemented in main.c. */
void relay_on(void);
void relay_off(void);
/* Pilot PWM duty cycle in 0.1 %; 1000 holds the pilot high (no PWM). */
void set_pwm_duty_cycle(uint16_t permille);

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
	/* Raised by the protection module through j1772_trip(). */
	J1772_ERR_OVERCURRENT,   /* Vehicle draws more than offered */
	J1772_ERR_OVERTEMP,      /* Temperature too high */
	J1772_ERR_UNDERTEMP,     /* Temperature too low */
	J1772_ERR_TEMP_SENSOR,   /* Temperature reading implausible */
	J1772_ERR_VOLTAGE,       /* Supply voltage out of range while charging */
	J1772_ERR_METER,         /* Energy meter failed or implausible */
	J1772_ERR_RELAY_WELD,    /* Current flowing with the relay open */
};

/* Run the state machine. Called every 10 ms from the ADC interrupt. */
void j1772_tick(void);

/* Settings, may be called from thread context at any time. */
void j1772_set_charge_enabled(bool enabled);
void j1772_set_charge_current_limit(uint16_t current_ma);

/* Status, may be called from thread context at any time. */
enum j1772_state j1772_get_state(void);
/* The latched error, or the error that a stop in progress will latch. */
enum j1772_error j1772_get_error(void);
bool j1772_relay_closed(void);
/* The current offered on the pilot in mA, or 0 when no PWM is offered. */
uint16_t j1772_get_offered_current(void);

/* Protection interface, may be called from thread context at any time. */

/* Upper limit for the offered current in mA, for derating. The offered
 * current is the lower of this and the user's limit. */
void j1772_set_protection_limit(uint16_t current_ma);

/* While inhibited, charging is not started and an ongoing charge is stopped
 * the normal way (PWM withdrawn first). No error is raised. */
void j1772_set_inhibit(bool inhibit);

/* The values last set through the two functions above. */
uint16_t j1772_get_protection_limit(void);
bool j1772_is_inhibited(void);

/* Raise a latched error. Ignored if an error is already latched. Pilot,
 * overcurrent and relay weld errors open the relay immediately. Temperature,
 * voltage and meter errors during charging first stop the charge the normal
 * way: PWM is withdrawn and the relay opens when the vehicle goes to B, or
 * after the stopping timeout (5 s). */
void j1772_trip(enum j1772_error e);

/* Clear a latched error. The error latches again if the cause remains. Errors
 * are also cleared automatically when the vehicle is disconnected. */
void j1772_clear_error(void);

#endif /* SRC_J1772_H_ */
