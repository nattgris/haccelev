#ifndef SRC_REBOOT_H_
#define SRC_REBOOT_H_

#include <stdbool.h>

enum reboot_mode {
	REBOOT_NORMAL,
	/* ST's ROM bootloader, for a firmware update over USB DFU. */
	REBOOT_ROM_DFU,
};

/* Request a reset. A charge in progress is first stopped the normal way, so
 * that the relay does not break the load current. */
void reboot_request(enum reboot_mode mode);

/* Carry out a requested reset when it is safe. Call from the main loop. */
void reboot_poll(void);

#endif /* SRC_REBOOT_H_ */
