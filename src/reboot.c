#include "reboot.h"
#include "j1772.h"
#include "main.h"

/* Longest wait for a charge to stop; the J1772 stop sequence itself opens
 * the relay within 5 s. */
#define STOP_TIMEOUT_MS 6000

/* Minimum delay before the reset, so that a reply to the request (on the
 * link, a few bytes) has been sent. */
#define MIN_DELAY_MS 50

/* Time for the RC network on BOOT0 to charge through PB5. It holds BOOT0
 * high through the reset, while PB5 is a floating input, until the boot pins
 * have been sampled. */
#define BOOT0_CHARGE_MS 100

static enum { IDLE, STOPPING, BOOT0_CHARGING } state;
static enum reboot_mode mode;
static uint32_t state_time;

void reboot_request(enum reboot_mode m)
{
	if (state != IDLE) {
		return;
	}
	/* The charge enable setting itself is unchanged, and applies again
	 * after the reset. */
	j1772_set_charge_enabled(false);
	mode = m;
	state = STOPPING;
	state_time = HAL_GetTick();
}

void reboot_poll(void)
{
	uint32_t elapsed = HAL_GetTick() - state_time;

	switch (state) {
	case IDLE:
		return;

	case STOPPING:
		if (elapsed < MIN_DELAY_MS ||
		    (j1772_relay_closed() && elapsed < STOP_TIMEOUT_MS)) {
			return;
		}
		if (mode == REBOOT_NORMAL) {
			NVIC_SystemReset();
		}
		/* The relay is normally open by now; make sure. */
		relay_off();
		HAL_GPIO_WritePin(BOOT0_CTRL_GPIO_Port, BOOT0_CTRL_Pin, GPIO_PIN_SET);
		state = BOOT0_CHARGING;
		state_time = HAL_GetTick();
		return;

	case BOOT0_CHARGING:
		if (elapsed >= BOOT0_CHARGE_MS) {
			NVIC_SystemReset();
		}
		return;
	}
}
