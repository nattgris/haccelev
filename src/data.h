#ifndef SRC_DATA_H_
#define SRC_DATA_H_

#include <lvgl.h>

struct data {
	/* Measurements */
	lv_subject_t *voltage;
	lv_subject_t *temperature;
	lv_subject_t *current;
	lv_subject_t *power;
	lv_subject_t *energy;
	/* Settings */
	lv_subject_t *current_limit;
	lv_subject_t *enable_charge;
	/* State */
	lv_subject_t *charge_state;
	lv_subject_t *limited_current;
	lv_subject_t *limit_reason;
	lv_subject_t *active_errors;
	lv_subject_t *latched_errors;
};

#endif /* SRC_DATA_H_ */
