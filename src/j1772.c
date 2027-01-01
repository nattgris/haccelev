#include "analog.h"
#include "j1772.h"
#include <stdbool.h>

/* All timing is in control ticks of 10 ms. */
#define STARTUP_TICKS 50          /* Let the pilot filters settle */
#define DEBOUNCE_TICKS 3          /* A pilot band must be stable this long */
#define PWM_SETTLE_TICKS 10       /* Negative half settles after PWM starts */
/* The relay may close only after the diode check has run long enough to have
 * tripped on a missing diode. */
#define RELAY_READY_TICKS (PWM_SETTLE_TICKS + DEBOUNCE_TICKS + 1)
#define STOPPING_TIMEOUT_TICKS 500 /* Max time to wait for the vehicle to stop */

/* Diode check: the negative half must be close to -12 V while PWM is on. */
#define DIODE_MAX_MV (-10500)

#define CURRENT_MIN_MA 6000
#define CURRENT_MAX_MA 25000

/* Pilot voltage bands in mV, IEC 61851-1 nominal values +-1 V. Readings in
 * the gaps between two bands keep the previous band (hysteresis). */
enum band {
	BAND_A,       /* 12 V */
	BAND_B,       /*  9 V */
	BAND_C,       /*  6 V */
	BAND_D,       /*  3 V */
	BAND_E,       /*  0 V */
	BAND_INVALID,
};

struct band_range {
	int16_t min_mv;
	int16_t max_mv;
};

static const struct band_range band_ranges[] = {
	[BAND_A] = { 11000, 14000 },
	[BAND_B] = {  8000, 10000 },
	[BAND_C] = {  5000,  7000 },
	[BAND_D] = {  2000,  4000 },
	[BAND_E] = { -1000,  1000 },
};

static volatile enum j1772_state state = J1772_STARTUP;
static volatile enum j1772_error error = J1772_ERR_NONE;
static volatile bool charge_enabled;
static volatile uint16_t charge_current_limit = CURRENT_MIN_MA;
static volatile uint16_t protection_limit = CURRENT_MAX_MA;
static volatile bool inhibited;
static volatile enum j1772_error trip_request = J1772_ERR_NONE;
/* An error waiting for the normal stop sequence to finish. */
static volatile enum j1772_error pending_error = J1772_ERR_NONE;
static volatile bool clear_error_request;
static volatile bool relay_closed;
static volatile uint16_t offered_current;

static unsigned state_ticks;   /* Ticks since entering the current state */
static unsigned pwm_ticks;     /* Ticks since PWM was turned on (saturating at
                                  RELAY_READY_TICKS), 0 if off */
static enum band band = BAND_INVALID; /* Debounced pilot band */

static uint16_t clamp_current(uint16_t current)
{
	if (current > CURRENT_MAX_MA) {
		return CURRENT_MAX_MA;
	}
	if (current < CURRENT_MIN_MA) {
		return CURRENT_MIN_MA;
	}
	return current;
}

static uint16_t current_to_duty_cycle(uint16_t current)
{
	/* IEC 61851-1: duty cycle [%] = current [A] / 0.6 for 6..51 A, here in
	 * 0.1 % units. Rounding down offers slightly less than requested, never
	 * more. */
	return clamp_current(current) / 60;
}

/* Classify a reading, using the previous band to resolve readings in the gap
 * between two adjacent bands. */
static enum band classify(int16_t mv, enum band previous)
{
	for (enum band b = BAND_A; b < BAND_INVALID; b++) {
		if (mv >= band_ranges[b].min_mv && mv <= band_ranges[b].max_mv) {
			return b;
		}
	}

	/* In a gap: keep the previous band if it borders the gap. */
	if (previous < BAND_INVALID) {
		if (previous > BAND_A && mv > band_ranges[previous].max_mv &&
		    mv < band_ranges[previous - 1].min_mv) {
			return previous;
		}
		if (previous < BAND_E && mv < band_ranges[previous].min_mv &&
		    mv > band_ranges[previous + 1].max_mv) {
			return previous;
		}
	}

	return BAND_INVALID;
}

static void update_band(int16_t mv)
{
	static enum band candidate = BAND_INVALID;
	static unsigned candidate_ticks;

	enum band raw = classify(mv, band);

	if (raw == band) {
		candidate_ticks = 0;
		return;
	}

	if (raw != candidate) {
		candidate = raw;
		candidate_ticks = 0;
	}

	if (++candidate_ticks >= DEBOUNCE_TICKS) {
		band = candidate;
		candidate_ticks = 0;
	}
}

static void change_state(enum j1772_state new_state)
{
	state = new_state;
	state_ticks = 0;
}

static void set_error(enum j1772_error e)
{
	error = e;
	pending_error = J1772_ERR_NONE;
	change_state(J1772_ERROR);
}

/* Errors where the vehicle behaves correctly and nothing needs the relay
 * open within milliseconds. While charging, these stop the normal way first
 * (PWM withdrawn, relay opened when the vehicle goes to B or after the
 * timeout) so that the relay does not break the load current. */
static bool is_soft_error(enum j1772_error e)
{
	switch (e) {
	case J1772_ERR_OVERTEMP:
	case J1772_ERR_UNDERTEMP:
	case J1772_ERR_TEMP_SENSOR:
	case J1772_ERR_VOLTAGE:
	case J1772_ERR_METER:
		return true;
	default:
		return false;
	}
}

static bool charge_allowed(void)
{
	return charge_enabled && !inhibited && pending_error == J1772_ERR_NONE;
}

static uint16_t current_limit(void)
{
	uint16_t user = charge_current_limit;
	uint16_t prot = protection_limit;
	return clamp_current(user < prot ? user : prot);
}

/* PWM has been offered long enough for the diode check to have run, and the
 * negative half is currently fine. */
static bool ready_to_close(const struct analog_pilot_data *pilot)
{
	return pwm_ticks >= RELAY_READY_TICKS && pilot->neg <= DIODE_MAX_MV;
}

/* Go to the state matching the vehicle's request, without offering PWM. */
static void enter_idle_state_for_band(void)
{
	switch (band) {
	case BAND_A:
		change_state(J1772_A);
		break;
	case BAND_B:
		change_state(J1772_B1);
		break;
	case BAND_C:
		change_state(J1772_C1);
		break;
	default:
		/* Handled by the error checks on the next tick. */
		change_state(J1772_A);
		break;
	}
}

void j1772_tick(void)
{
	const struct analog_pilot_data pilot = analog_get_pilot();
	bool want_pwm = false;
	bool want_relay = false;

	update_band(pilot.pos);
	state_ticks++;

	/* Errors raised by the protection module. */
	enum j1772_error trip = trip_request;
	if (trip != J1772_ERR_NONE) {
		trip_request = J1772_ERR_NONE;
		if (state == J1772_ERROR) {
			/* Already latched. */
		} else if (is_soft_error(trip) &&
		           (state == J1772_C2 || state == J1772_STOPPING)) {
			if (pending_error == J1772_ERR_NONE) {
				pending_error = trip;
			}
		} else {
			set_error(trip);
		}
	}

	/* Fault detection, except while starting up or already in error. */
	if (state != J1772_STARTUP && state != J1772_ERROR) {
		static unsigned diode_fail_ticks;

		if (band == BAND_D) {
			set_error(J1772_ERR_PILOT_D);
		} else if (band == BAND_E) {
			set_error(J1772_ERR_PILOT_E);
		} else if (band == BAND_INVALID) {
			set_error(J1772_ERR_PILOT_INVALID);
		} else if (pwm_ticks >= PWM_SETTLE_TICKS && pilot.neg > DIODE_MAX_MV) {
			if (++diode_fail_ticks >= DEBOUNCE_TICKS) {
				set_error(J1772_ERR_DIODE);
			}
		} else {
			diode_fail_ticks = 0;
		}
	}

	switch (state) {
	case J1772_STARTUP:
		if (state_ticks >= STARTUP_TICKS) {
			enter_idle_state_for_band();
		}
		break;

	case J1772_A:
		if (band == BAND_B) {
			change_state(J1772_B1);
		} else if (band == BAND_C) {
			change_state(J1772_C1);
		}
		break;

	case J1772_B1:
		if (band == BAND_A) {
			change_state(J1772_A);
		} else if (charge_allowed()) {
			change_state(J1772_B2);
			want_pwm = true;
		} else if (band == BAND_C) {
			change_state(J1772_C1);
		}
		break;

	case J1772_B2:
		want_pwm = true;
		if (band == BAND_A) {
			change_state(J1772_A);
			want_pwm = false;
		} else if (!charge_allowed()) {
			change_state(J1772_B1);
			want_pwm = false;
		} else if (band == BAND_C && ready_to_close(&pilot)) {
			change_state(J1772_C2);
			want_relay = true;
		}
		break;

	case J1772_C1:
		/* Entered without the relay having been closed: never close it here.
		 * If charging becomes allowed, offer PWM first and close the relay
		 * only once the diode check has had time to run. */
		if (band == BAND_A) {
			change_state(J1772_A);
		} else if (band == BAND_B) {
			change_state(J1772_B1);
		} else if (charge_allowed()) {
			want_pwm = true;
			if (ready_to_close(&pilot)) {
				change_state(J1772_C2);
				want_relay = true;
			}
		}
		break;

	case J1772_C2:
		want_pwm = true;
		want_relay = true;
		if (band == BAND_A) {
			change_state(J1772_A);
			want_pwm = false;
			want_relay = false;
		} else if (band == BAND_B) {
			change_state(J1772_B2);
			want_relay = false;
		} else if (!charge_allowed()) {
			/* Withdraw PWM but keep the relay closed until the vehicle has
			 * stopped drawing current and moved to B, or a timeout. */
			change_state(J1772_STOPPING);
			want_pwm = false;
		}
		break;

	case J1772_STOPPING:
		want_relay = true;
		if (band == BAND_A) {
			change_state(J1772_A);
			want_relay = false;
		} else if (band == BAND_B) {
			change_state(J1772_B1);
			want_relay = false;
		} else if (state_ticks >= STOPPING_TIMEOUT_TICKS) {
			change_state(J1772_C1);
			want_relay = false;
		} else if (charge_allowed()) {
			change_state(J1772_C2);
			want_pwm = true;
		}
		break;

	case J1772_ERROR:
		if (band == BAND_A || clear_error_request) {
			error = J1772_ERR_NONE;
			enter_idle_state_for_band();
		}
		break;
	}
	clear_error_request = false;

	/* A pending error latches once the stop sequence has ended, whichever
	 * way it ended. */
	if (pending_error != J1772_ERR_NONE && state != J1772_C2 &&
	    state != J1772_STOPPING) {
		set_error(pending_error);
	}

	/* An error found above overrides whatever the state handler wanted. */
	if (state == J1772_ERROR) {
		want_pwm = false;
		want_relay = false;
	}

	/* Outputs. Without PWM the pilot is a steady +12 V (x1). The error state
	 * also uses +12 V rather than -12 V (state F) so that disconnection of
	 * the vehicle can be detected to clear the error. */
	if (want_relay) {
		relay_on();
	} else {
		relay_off();
	}
	relay_closed = want_relay;

	if (want_pwm) {
		uint16_t current = current_limit();
		set_pwm_duty_cycle(current_to_duty_cycle(current));
		offered_current = current;
		if (pwm_ticks < RELAY_READY_TICKS) {
			pwm_ticks++;
		}
	} else {
		set_pwm_duty_cycle(1000);
		offered_current = 0;
		pwm_ticks = 0;
	}
}

void j1772_set_charge_enabled(bool enabled)
{
	charge_enabled = enabled;
}

void j1772_set_charge_current_limit(uint16_t current_ma)
{
	charge_current_limit = current_ma;
}

enum j1772_state j1772_get_state(void)
{
	return state;
}

enum j1772_error j1772_get_error(void)
{
	enum j1772_error e = error;
	return e != J1772_ERR_NONE ? e : pending_error;
}

bool j1772_relay_closed(void)
{
	return relay_closed;
}

uint16_t j1772_get_offered_current(void)
{
	return offered_current;
}

void j1772_set_protection_limit(uint16_t current_ma)
{
	protection_limit = current_ma;
}

void j1772_set_inhibit(bool inhibit)
{
	inhibited = inhibit;
}

uint16_t j1772_get_protection_limit(void)
{
	return protection_limit;
}

bool j1772_is_inhibited(void)
{
	return inhibited;
}

void j1772_trip(enum j1772_error e)
{
	trip_request = e;
}

void j1772_clear_error(void)
{
	clear_error_request = true;
}
