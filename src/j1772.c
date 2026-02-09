#include "analog.h"
#include "j1772.h"
#include <stdbool.h>

enum j1772_cp_state {
	A1,
	A2,
	B1,
	B2,
	C1,
	C2,
	F,
	E,
};

static enum j1772_cp_state cp_state = A1;
static bool charge_enabled;
static uint16_t charge_current_limit;

static uint8_t current_to_duty_cycle(uint16_t current)
{
	if (current > 25000) {
		current = 25000;
	} else if (current < 6000) {
		current = 6000;
	}

	return current / 600;
}

static void change_state(enum j1772_cp_state state)
{
	cp_state = state;
}

static void state_a1(void)
{
	if (analog_get_pilot()->pos < 10000) {
		change_state(B1);
	}
}

static void state_a2(void)
{
	change_state(A1);
}

static void state_b1(void)
{
	if (analog_get_pilot()->pos >= 11000) {
		change_state(A1);
	} else if (charge_enabled) {
		change_state(B2);
	} else if (analog_get_pilot()->pos < 7000) {
		change_state(C1);
	}
}

static void state_b2(void)
{
	if (analog_get_pilot()->pos >= 11000) {
		change_state(A2);
	} else if (!charge_enabled) {
		change_state(B1);
	} else if (analog_get_pilot()->pos < 7000) {
		change_state(C2);
	}
}

static void state_c1(void)
{
	if (analog_get_pilot()->pos >= 8000) {
		change_state(B1);
	} else if (charge_enabled) {
		change_state(C2);
	}
}

static void state_c2(void)
{
	if (analog_get_pilot()->pos >= 8000) {
		change_state(B2);
	} else if (!charge_enabled) {
		change_state(C1);
	}
}

static void state_e(void)
{

}

static void state_f(void)
{

}

static void (*const state_func[])(void) = {
	[A1] = state_a1,
	[A2] = state_a2,
	[B1] = state_b1,
	[B2] = state_b2,
	[C1] = state_c1,
	[C2] = state_c2,
	[E] = state_e,
	[F] = state_f,
};

void j1772_state_update(void)
{
	state_func[cp_state]();

	if (cp_state == C1 || cp_state == C2) {
		relay_on();
	} else {
		relay_off();
	}

	if (cp_state == A2 || cp_state == B2 || cp_state == C2) {
		set_pwm_duty_cycle(current_to_duty_cycle(charge_current_limit));
	} else if (cp_state == F) {
		set_pwm_duty_cycle(0);
	} else {
		set_pwm_duty_cycle(100);
	}
}

void j1772_set_charge_enabled(bool enabled)
{
	charge_enabled = enabled;
}

void j1772_set_charge_current_limit(uint16_t current)
{
	charge_current_limit = current;
}
