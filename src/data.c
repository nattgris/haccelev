#include "data.h"

static struct data data;

void data_init(void)
{
	data.current = lv_subject_create(LV_SUBJECT_TYPE_INT);
	data.energy = lv_subject_create(LV_SUBJECT_TYPE_INT);
	data.power = lv_subject_create(LV_SUBJECT_TYPE_INT);
	data.temperature = lv_subject_create(LV_SUBJECT_TYPE_INT);
	data.voltage = lv_subject_create(LV_SUBJECT_TYPE_INT);
	data.current_limit = lv_subject_create(LV_SUBJECT_TYPE_INT);
	lv_subject_set_min_value_int(data.current_limit, 6000);
	lv_subject_set_max_value_int(data.current_limit, 25000);
	lv_subject_set_int(data.current_limit, 6000);
	data.enable_charge = lv_subject_create(LV_SUBJECT_TYPE_INT);
	lv_subject_set_min_value_int(data.enable_charge, 0);
	lv_subject_set_max_value_int(data.enable_charge, 1);
	data.charge_state = lv_subject_create(LV_SUBJECT_TYPE_INT);
	lv_subject_set_min_value_int(data.charge_state, 0); /* A1 */
	lv_subject_set_max_value_int(data.charge_state, 7); /* F */
}
