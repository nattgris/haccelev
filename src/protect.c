#include "protect.h"
#include "analog.h"
#include "j1772.h"
#include "meter.h"

/* All durations are in protect_update() periods of 100 ms. */

/* Temperature limits in 0.1 degC. The trip limits are starting values: the
 * original firmware tripped at 50 degC, and the sensor location is unknown. */
#define TEMP_DERATE_START 500     /* Start reducing the current */
#define TEMP_DERATE_END 580       /* Minimum current reached */
#define TEMP_TRIP_HIGH 600
#define TEMP_CLEAR_HIGH 500
#define TEMP_TRIP_LOW (-300)
#define TEMP_CLEAR_LOW (-250)
#define TEMP_PLAUSIBLE_MIN (-500) /* Outside this, the sensor has failed */
#define TEMP_PLAUSIBLE_MAX 1250
/* The fan is loud, so it only runs on temperature. The sensor measures the
 * air near the transformer, which is the main heat source. */
#define FAN_ON_TEMP 450
#define FAN_OFF_TEMP 400

/* Voltage limits in V/100. The no-load output is about 250 V because of the
 * transformer ratio (0.622), and drops under load. */
#define VOLTAGE_MIN 18000         /* Trip while charging */
#define VOLTAGE_MAX 26000
#define VOLTAGE_TRIP_PERIODS 20
#define VOLTAGE_START_MIN 19000   /* Do not start charging outside this */
#define VOLTAGE_START_MAX 25500
#define VOLTAGE_PLAUSIBLE_MIN 10000 /* Outside this, the meter has failed */
#define VOLTAGE_PLAUSIBLE_MAX 30000

/* Overcurrent, in mA above the offered current. After the offered current is
 * reduced, the vehicle has 5 s to follow (IEC 61851-1). */
#define OVERCURRENT_MARGIN 1000
#define OVERCURRENT_TRIP_PERIODS 50
#define OVERCURRENT_FAST_MARGIN 6000
#define OVERCURRENT_FAST_PERIODS 2
#define OFFERED_REDUCE_GRACE 50

/* Relay weld: current through the meter while the relay has been open for a
 * while means that the relay contacts are stuck. */
#define WELD_CURRENT 500          /* mA */
#define WELD_SETTLE_PERIODS 20    /* After opening the relay, includes the
                                     meter's RMS averaging time */
#define WELD_TRIP_PERIODS 3

#define METER_FAIL_PERIODS 3

#define CURRENT_MIN_MA 6000
#define CURRENT_MAX_MA 25000

/* SysStatus: checksum errors and reserved bits that read as 0. */
#define STATUS_CHECKSUM_ERRORS 0xf000
#define STATUS_RESERVED 0x0f1d

void fan_on(void);
void fan_off(void);

static struct protect_measurements meas;
static bool meter_init_ok;

static bool meter_failed;
static bool weld_detected;
static bool overtemp;
static bool undertemp;

/* Read the meter. Returns false if the readings cannot be trusted. */
static bool sample_meter(void)
{
	uint16_t status = meter_get_status();
	meas.urms_cv = meter_get_urms();
	meas.irms_ma = meter_get_irms();
	meas.power_w = meter_get_power();
	meas.energy = meter_get_energy_consumed();

	bool ok = !meter_get_error() &&
	          (status & (STATUS_CHECKSUM_ERRORS | STATUS_RESERVED)) == 0 &&
	          meas.urms_cv >= VOLTAGE_PLAUSIBLE_MIN &&
	          meas.urms_cv <= VOLTAGE_PLAUSIBLE_MAX;
	meter_clear_error();
	return ok;
}

static void check_meter(bool sample_ok)
{
	static unsigned fail_count;

	if (!meter_init_ok) {
		meter_failed = true;
	} else if (!sample_ok) {
		if (fail_count < METER_FAIL_PERIODS) {
			fail_count++;
		}
		if (fail_count >= METER_FAIL_PERIODS) {
			meter_failed = true;
		}
	} else {
		fail_count = 0;
		meter_failed = false;
	}
}

static void check_temperature(void)
{
	int16_t t = meas.temp_dc;

	if (t > TEMP_TRIP_HIGH) {
		overtemp = true;
	} else if (t < TEMP_CLEAR_HIGH) {
		overtemp = false;
	}

	if (t < TEMP_TRIP_LOW) {
		undertemp = true;
	} else if (t > TEMP_CLEAR_LOW) {
		undertemp = false;
	}
}

static uint16_t temperature_limit(void)
{
	int16_t t = meas.temp_dc;

	if (t <= TEMP_DERATE_START) {
		return CURRENT_MAX_MA;
	}
	if (t >= TEMP_DERATE_END) {
		return CURRENT_MIN_MA;
	}
	return CURRENT_MAX_MA - (int32_t)(t - TEMP_DERATE_START) *
	       (CURRENT_MAX_MA - CURRENT_MIN_MA) /
	       (TEMP_DERATE_END - TEMP_DERATE_START);
}

static void check_voltage(bool relay_closed)
{
	static unsigned out_of_range_count;
	static bool start_inhibit;
	uint16_t u = meas.urms_cv;

	if (relay_closed && (u < VOLTAGE_MIN || u > VOLTAGE_MAX)) {
		if (++out_of_range_count >= VOLTAGE_TRIP_PERIODS) {
			j1772_trip(J1772_ERR_VOLTAGE);
			out_of_range_count = 0;
		}
	} else {
		out_of_range_count = 0;
	}

	/* Hysteresis of 5 V on the start window. */
	if (u < VOLTAGE_START_MIN || u > VOLTAGE_START_MAX) {
		start_inhibit = true;
	} else if (u >= VOLTAGE_START_MIN + 500 && u <= VOLTAGE_START_MAX - 500) {
		start_inhibit = false;
	}

	/* Only inhibit starting: an ongoing charge is covered by the trip above,
	 * and the voltage drops under load. */
	j1772_set_inhibit(start_inhibit && !relay_closed);
}

static void check_overcurrent(bool relay_closed)
{
	static uint16_t reference;
	static unsigned grace;
	static unsigned over_count;
	static unsigned fast_count;
	uint16_t offered = j1772_get_offered_current();

	/* Compare with the highest current offered during the last 5 s. While
	 * stopping, the offered current is 0 and the reference decays after the
	 * grace period. */
	if (offered >= reference) {
		reference = offered;
		grace = OFFERED_REDUCE_GRACE;
	} else if (grace > 0) {
		grace--;
	} else {
		reference = offered;
	}

	if (!relay_closed) {
		over_count = 0;
		fast_count = 0;
		return;
	}

	if (meas.irms_ma > reference + OVERCURRENT_FAST_MARGIN) {
		if (++fast_count >= OVERCURRENT_FAST_PERIODS) {
			j1772_trip(J1772_ERR_OVERCURRENT);
		}
	} else {
		fast_count = 0;
	}

	if (meas.irms_ma > reference + OVERCURRENT_MARGIN) {
		if (++over_count >= OVERCURRENT_TRIP_PERIODS) {
			j1772_trip(J1772_ERR_OVERCURRENT);
		}
	} else {
		over_count = 0;
	}
}

static void check_weld(bool relay_closed)
{
	static unsigned open_count;
	static unsigned current_count;

	if (relay_closed) {
		open_count = 0;
		current_count = 0;
		return;
	}

	if (open_count < WELD_SETTLE_PERIODS) {
		open_count++;
		return;
	}

	if (meas.irms_ma > WELD_CURRENT) {
		if (++current_count >= WELD_TRIP_PERIODS) {
			/* Sticky until reset: the relay cannot be trusted anymore. */
			weld_detected = true;
		}
	} else {
		current_count = 0;
	}
}

static void control_fan(void)
{
	static bool on;

	if (meas.temp_dc > FAN_ON_TEMP) {
		on = true;
	} else if (meas.temp_dc < FAN_OFF_TEMP) {
		on = false;
	}

	if (on) {
		fan_on();
	} else {
		fan_off();
	}
}

void protect_init(bool meter_ok)
{
	meter_init_ok = meter_ok;
	meas.temp_dc = analog_get_temp();
}

void protect_update(void)
{
	bool relay_closed = j1772_relay_closed();

	check_meter(sample_meter());
	meas.meter_ok = !meter_failed;
	meas.temp_dc = analog_get_temp();

	bool temp_sensor_failed = meas.temp_dc < TEMP_PLAUSIBLE_MIN ||
	                          meas.temp_dc > TEMP_PLAUSIBLE_MAX;

	check_temperature();
	if (!meter_failed) {
		check_voltage(relay_closed);
		check_overcurrent(relay_closed);
		check_weld(relay_closed);
	}

	j1772_set_protection_limit(temperature_limit());

	/* Persistent faults are raised on every update, so that the error comes
	 * back after being cleared for as long as the cause remains. */
	if (weld_detected) {
		j1772_trip(J1772_ERR_RELAY_WELD);
	} else if (meter_failed) {
		j1772_trip(J1772_ERR_METER);
	} else if (temp_sensor_failed) {
		j1772_trip(J1772_ERR_TEMP_SENSOR);
	} else if (overtemp) {
		j1772_trip(J1772_ERR_OVERTEMP);
	} else if (undertemp) {
		j1772_trip(J1772_ERR_UNDERTEMP);
	}

	if (temp_sensor_failed) {
		/* Cool as well as possible without a temperature reading. */
		fan_on();
	} else {
		control_fan();
	}
}

const struct protect_measurements *protect_get_measurements(void)
{
	return &meas;
}
