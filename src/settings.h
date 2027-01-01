#ifndef SRC_SETTINGS_H_
#define SRC_SETTINGS_H_

#include <stdbool.h>
#include <stdint.h>

/* Settings that survive a power cycle, stored in the I2C EEPROM. */
struct settings {
	bool charge_enable;
	uint16_t fallback_current; /* 0.1 A */
};

/* Read the stored settings into s. Returns false, leaving s unchanged, if
 * there are none or they cannot be read. */
bool settings_load(struct settings *s);

/* Store s once it has stayed unchanged for a while. Does nothing if s equals
 * what is already stored. */
void settings_save(const struct settings *s);

/* Perform a pending write. Call regularly from the main loop. */
void settings_poll(void);

#endif /* SRC_SETTINGS_H_ */
