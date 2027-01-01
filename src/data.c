#include "data.h"
#include "common.h"
#include "j1772.h"
#include "protect.h"
#include "reboot.h"
#include "settings.h"

/* Measurements change on every reading; update them at this period only, so
 * that the display and the link are not flooded. */
#define MEASUREMENT_UPDATES 5 /* data_update() calls, 500 ms */

/* Current settings in 0.1 A. */
#define CURRENT_MIN 60
#define CURRENT_MAX 250
#define FALLBACK_DEFAULT 60

static const char *const state_options[] = {
	[J1772_STARTUP] = "Startup",
	[J1772_A] = "A",
	[J1772_B1] = "B1",
	[J1772_B2] = "B2",
	[J1772_C1] = "C1",
	[J1772_C2] = "C2",
	[J1772_STOPPING] = "Stopping",
	[J1772_ERROR] = "Error",
};
_Static_assert(countof(state_options) == J1772_ERROR + 1, "state options");

static const char *const error_options[] = {
	[J1772_ERR_NONE] = "None",
	[J1772_ERR_PILOT_D] = "Pilot D",
	[J1772_ERR_PILOT_E] = "Pilot E",
	[J1772_ERR_PILOT_INVALID] = "Pilot invalid",
	[J1772_ERR_DIODE] = "Diode",
	[J1772_ERR_OVERCURRENT] = "Overcurrent",
	[J1772_ERR_OVERTEMP] = "Overtemperature",
	[J1772_ERR_UNDERTEMP] = "Undertemperature",
	[J1772_ERR_TEMP_SENSOR] = "Temperature sensor",
	[J1772_ERR_VOLTAGE] = "Voltage",
	[J1772_ERR_METER] = "Meter",
	[J1772_ERR_RELAY_WELD] = "Relay weld",
};
_Static_assert(countof(error_options) == J1772_ERR_RELAY_WELD + 1, "error options");

static const char *const limit_reason_options[] = {
	[DATA_LIMIT_NONE] = "None",
	[DATA_LIMIT_USER] = "User",
	[DATA_LIMIT_TEMPERATURE] = "Temperature",
	[DATA_LIMIT_LINK_LOST] = "Link lost",
	[DATA_LIMIT_VOLTAGE] = "Voltage",
};

#define INT_ENTITY(id_, flags_, dec_, unit_, min_, max_, step_) \
	{ .id = id_, .type = DATA_TYPE_INT, .flags = flags_, .decimals = dec_, \
	  .unit = unit_, .min = min_, .max = max_, .step = step_ }
#define BOOL_ENTITY(id_, flags_) \
	{ .id = id_, .type = DATA_TYPE_BOOL, .flags = flags_, .min = 0, .max = 1, \
	  .step = 1 }
#define ENUM_ENTITY(id_, options_) \
	{ .id = id_, .type = DATA_TYPE_ENUM, .min = 0, \
	  .max = countof(options_) - 1, .step = 1, .options = options_, \
	  .option_count = countof(options_) }

static const struct data_entity entities[DATA_COUNT] = {
	[DATA_VOLTAGE] = INT_ENTITY("voltage", 0, 2, "V", 0, 100000, 1),
	[DATA_CURRENT] = INT_ENTITY("current", 0, 3, "A", 0, 100000, 1),
	[DATA_POWER] = INT_ENTITY("power", 0, 0, "W", -100000, 100000, 1),
	/* In Wh, presented as kWh. */
	[DATA_ENERGY_TOTAL] = INT_ENTITY("energy_total", 0, 3, "kWh", 0, INT32_MAX, 1),
	[DATA_SESSION_ENERGY] = INT_ENTITY("session_energy", 0, 3, "kWh", 0, INT32_MAX, 1),
	[DATA_TEMPERATURE] = INT_ENTITY("temperature", 0, 1, "°C", -1000, 2000, 1),
	[DATA_STATE] = ENUM_ENTITY("state", state_options),
	[DATA_ERROR] = ENUM_ENTITY("error", error_options),
	[DATA_VEHICLE_CONNECTED] = BOOL_ENTITY("vehicle_connected", 0),
	[DATA_RELAY] = BOOL_ENTITY("relay", 0),
	[DATA_OFFERED_CURRENT] = INT_ENTITY("offered_current", 0, 1, "A", 0, CURRENT_MAX, 1),
	[DATA_LIMIT_REASON] = ENUM_ENTITY("limit_reason", limit_reason_options),
	[DATA_CHARGE_ENABLE] = BOOL_ENTITY("charge_enable",
	                                   DATA_FLAG_WRITABLE | DATA_FLAG_PERSISTENT),
	[DATA_CURRENT_LIMIT] = INT_ENTITY("current_limit", DATA_FLAG_WRITABLE, 1, "A",
	                                  CURRENT_MIN, CURRENT_MAX, 1),
	[DATA_FALLBACK_CURRENT] = INT_ENTITY("fallback_current",
	                                     DATA_FLAG_WRITABLE | DATA_FLAG_PERSISTENT,
	                                     1, "A", CURRENT_MIN, CURRENT_MAX, 1),
	[DATA_CLEAR_ERROR] = { .id = "clear_error", .type = DATA_TYPE_ACTION,
	                       .flags = DATA_FLAG_WRITABLE },
	/* Stops any charge and restarts into ST's ROM bootloader, for a
	 * firmware update over the external USB port (DFU). Power cycle, or
	 * let the DFU tool reset, to leave it. */
	[DATA_USB_UPDATE] = { .id = "usb_update", .type = DATA_TYPE_ACTION,
	                      .flags = DATA_FLAG_WRITABLE },
};

static lv_subject_t *subjects[DATA_COUNT];

static bool link_lost;
static bool connected;
static uint32_t session_start_wh;

const struct data_entity *data_entity(enum data_id id)
{
	return &entities[id];
}

lv_subject_t *data_subject(enum data_id id)
{
	return subjects[id];
}

int32_t data_get(enum data_id id)
{
	return subjects[id] ? lv_subject_get_int(subjects[id]) : 0;
}

static void set(enum data_id id, int32_t value)
{
	lv_subject_set_int(subjects[id], value);
}

bool data_write(enum data_id id, int32_t value)
{
	if (id >= DATA_COUNT || !(entities[id].flags & DATA_FLAG_WRITABLE)) {
		return false;
	}

	switch (id) {
	case DATA_CLEAR_ERROR:
		j1772_clear_error();
		break;
	case DATA_USB_UPDATE:
		reboot_request(REBOOT_ROM_DFU);
		break;
	default:
		set(id, value);
		break;
	}
	return true;
}

/* The limit passed to the J1772 state machine, in 0.1 A. */
static int32_t effective_limit(void)
{
	int32_t limit = data_get(DATA_CURRENT_LIMIT);
	int32_t fallback = data_get(DATA_FALLBACK_CURRENT);

	return link_lost && fallback < limit ? fallback : limit;
}

static void apply_current_limit(void)
{
	j1772_set_charge_current_limit(effective_limit() * 100);
}

static void save_settings(void)
{
	struct settings s = {
		.charge_enable = data_get(DATA_CHARGE_ENABLE),
		.fallback_current = data_get(DATA_FALLBACK_CURRENT),
	};
	settings_save(&s);
}

static void charge_enable_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)observer;
	j1772_set_charge_enabled(lv_subject_get_int(subject));
	save_settings();
}

static void current_limit_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)observer;
	(void)subject;
	apply_current_limit();
}

static void fallback_current_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)observer;
	(void)subject;
	apply_current_limit();
	save_settings();
}

void data_set_link_lost(bool lost)
{
	if (lost != link_lost) {
		link_lost = lost;
		apply_current_limit();
	}
}

void data_init(void)
{
	struct settings s = {
		.charge_enable = false,
		.fallback_current = FALLBACK_DEFAULT,
	};
	settings_load(&s);

	for (unsigned i = 0; i < DATA_COUNT; i++) {
		const struct data_entity *e = &entities[i];
		if (e->type == DATA_TYPE_ACTION) {
			continue;
		}
		subjects[i] = lv_subject_create(LV_SUBJECT_TYPE_INT);
		lv_subject_set_min_value_int(subjects[i], e->min);
		lv_subject_set_max_value_int(subjects[i], e->max);
		lv_subject_set_int(subjects[i], e->min > 0 ? e->min : 0);
	}

	set(DATA_CHARGE_ENABLE, s.charge_enable);
	set(DATA_FALLBACK_CURRENT, s.fallback_current);
	/* Not persisted: Home Assistant sets it again once connected. */
	set(DATA_CURRENT_LIMIT, data_get(DATA_FALLBACK_CURRENT));

	/* Adding an observer calls it once, which applies the restored values. */
	lv_subject_add_observer(subjects[DATA_CHARGE_ENABLE], charge_enable_cb, NULL);
	lv_subject_add_observer(subjects[DATA_CURRENT_LIMIT], current_limit_cb, NULL);
	lv_subject_add_observer(subjects[DATA_FALLBACK_CURRENT], fallback_current_cb, NULL);
}

static enum data_limit_reason limit_reason(void)
{
	int32_t limit = data_get(DATA_CURRENT_LIMIT);
	int32_t effective = effective_limit();
	int32_t protection = j1772_get_protection_limit() / 100;

	if (j1772_is_inhibited()) {
		return DATA_LIMIT_VOLTAGE;
	}
	if (protection < effective) {
		return DATA_LIMIT_TEMPERATURE;
	}
	if (effective < limit) {
		return DATA_LIMIT_LINK_LOST;
	}
	if (limit < CURRENT_MAX) {
		return DATA_LIMIT_USER;
	}
	return DATA_LIMIT_NONE;
}

static void update_measurements(void)
{
	const struct protect_measurements *m = protect_get_measurements();
	/* 3200 pulses/kWh in units of 0.1 pulse: 32 units per Wh. */
	uint32_t energy_wh = m->energy / 32;

	set(DATA_VOLTAGE, m->urms_cv);
	set(DATA_CURRENT, m->irms_ma);
	set(DATA_POWER, m->power_w);
	set(DATA_TEMPERATURE, m->temp_dc);
	set(DATA_ENERGY_TOTAL, energy_wh);
	if (connected) {
		set(DATA_SESSION_ENERGY, energy_wh - session_start_wh);
	}
}

void data_update(void)
{
	static unsigned count;
	enum j1772_state state = j1772_get_state();

	/* The vehicle state is unknown during startup and in the error state;
	 * keep the previous value there. */
	if (state == J1772_A) {
		connected = false;
	} else if (state != J1772_STARTUP && state != J1772_ERROR && !connected) {
		connected = true;
		/* A new session. */
		session_start_wh = protect_get_measurements()->energy / 32;
		set(DATA_SESSION_ENERGY, 0);
	}

	set(DATA_STATE, state);
	set(DATA_ERROR, j1772_get_error());
	set(DATA_VEHICLE_CONNECTED, connected);
	set(DATA_RELAY, j1772_relay_closed());
	set(DATA_OFFERED_CURRENT, j1772_get_offered_current() / 100);
	set(DATA_LIMIT_REASON, limit_reason());

	if (++count >= MEASUREMENT_UPDATES) {
		count = 0;
		update_measurements();
	}
}
