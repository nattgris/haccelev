#ifndef SRC_DATA_H_
#define SRC_DATA_H_

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

/* Central store of every value exposed by the charger, shared by the UI and
 * the link to Home Assistant. Each entity is an LVGL subject holding an
 * integer, described by a static descriptor. Use from the main loop only:
 * LVGL is not thread-safe. */

enum data_id {
	/* Measurements */
	DATA_VOLTAGE,
	DATA_CURRENT,
	DATA_POWER,
	DATA_ENERGY_TOTAL,
	DATA_SESSION_ENERGY,
	DATA_TEMPERATURE,
	/* State */
	DATA_STATE,
	DATA_ERROR,
	DATA_VEHICLE_CONNECTED,
	DATA_RELAY,
	DATA_OFFERED_CURRENT,
	DATA_LIMIT_REASON,
	/* Settings and actions */
	DATA_CHARGE_ENABLE,
	DATA_CURRENT_LIMIT,
	DATA_FALLBACK_CURRENT,
	DATA_CLEAR_ERROR,
	DATA_USB_UPDATE,
	DATA_COUNT
};

enum data_type {
	DATA_TYPE_INT,    /* Value is the quantity times 10^decimals */
	DATA_TYPE_BOOL,   /* 0 or 1 */
	DATA_TYPE_ENUM,   /* Index into options */
	DATA_TYPE_ACTION, /* Write-only trigger, has no subject or value */
};

#define DATA_FLAG_WRITABLE 0x01
#define DATA_FLAG_PERSISTENT 0x02

struct data_entity {
	const char *id;
	uint8_t type;
	uint8_t flags;
	uint8_t decimals;
	const char *unit;
	int32_t min;
	int32_t max;
	int32_t step;
	const char *const *options;
	uint8_t option_count;
};

/* Values of DATA_LIMIT_REASON. */
enum data_limit_reason {
	DATA_LIMIT_NONE,
	DATA_LIMIT_USER,
	DATA_LIMIT_TEMPERATURE,
	DATA_LIMIT_LINK_LOST,
	DATA_LIMIT_VOLTAGE,
};

/* Restore the settings and create the subjects. Call after lv_init(). */
void data_init(void);

/* Copy the state of the charger into the subjects. Call every
 * PROTECT_PERIOD_MS, after protect_update(). */
void data_update(void);

const struct data_entity *data_entity(enum data_id id);

/* The subject of an entity, or NULL for an action. */
lv_subject_t *data_subject(enum data_id id);

int32_t data_get(enum data_id id);

/* Write a writable entity, from the UI or the link. The value is clamped to
 * the entity's range; an action is triggered whatever the value. Returns
 * false if the entity is not writable. */
bool data_write(enum data_id id, int32_t value);

/* Report whether the link to Home Assistant has been lost. While lost, the
 * current is capped at the fallback current. */
void data_set_link_lost(bool lost);

#endif /* SRC_DATA_H_ */
