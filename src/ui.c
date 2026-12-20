#include "ui.h"
#include "analog.h"
#include "j1772.h"
#include "protect.h"
#include <lvgl.h>

static lv_obj_t *spinbox;
static lv_obj_t *voltage;
static lv_obj_t *temperature;
static lv_obj_t *current;
static lv_obj_t *power;
static lv_obj_t *energy;

static void lv_spinbox_increment_event_cb(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT) {
		lv_spinbox_increment(spinbox);
	}
}

static void lv_spinbox_decrement_event_cb(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT) {
		lv_spinbox_decrement(spinbox);
	}
}

static void lv_spinbox_event_cb(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	lv_obj_t *obj = lv_event_get_target_obj(e);
	if (code == LV_EVENT_VALUE_CHANGED) {
		j1772_set_charge_current_limit(lv_spinbox_get_value(obj) * 1000);
	}
}

void lv_example_spinbox_1(void)
{
	spinbox = lv_spinbox_create(lv_screen_active());
	lv_spinbox_set_range(spinbox, 6, 25);
	lv_spinbox_set_digit_count(spinbox, 2);
	//lv_spinbox_set_dec_point_pos(spinbox, 2);
	lv_spinbox_set_cursor_pos(spinbox, 0);
	lv_spinbox_step_prev(spinbox);
	lv_obj_set_width(spinbox, 100);
	lv_obj_center(spinbox);
	lv_obj_add_event_cb(spinbox, lv_spinbox_event_cb, LV_EVENT_ALL, NULL);

	int32_t h = lv_obj_get_height(spinbox);

	lv_obj_t *btn = lv_button_create(lv_screen_active());
	lv_obj_set_size(btn, h, h);
	lv_obj_align_to(btn, spinbox, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
	lv_obj_set_style_bg_image_src(btn, LV_SYMBOL_PLUS, 0);
	lv_obj_add_event_cb(btn, lv_spinbox_increment_event_cb, LV_EVENT_ALL, NULL);

	btn = lv_button_create(lv_screen_active());
	lv_obj_set_size(btn, h, h);
	lv_obj_align_to(btn, spinbox, LV_ALIGN_OUT_LEFT_MID, -5, 0);
	lv_obj_set_style_bg_image_src(btn, LV_SYMBOL_MINUS, 0);
	lv_obj_add_event_cb(btn, lv_spinbox_decrement_event_cb, LV_EVENT_ALL, NULL);
}

static void event_handler(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	lv_obj_t *obj = lv_event_get_target_obj(e);
	if (code == LV_EVENT_VALUE_CHANGED) {
		j1772_set_charge_enabled(lv_obj_has_state(obj, LV_STATE_CHECKED));
	}
}

void lv_example_switch_1(void)
{
	lv_obj_set_flex_flow(lv_screen_active(), LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(lv_screen_active(), LV_FLEX_ALIGN_CENTER,
	                      LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	lv_obj_t *sw;

	sw = lv_switch_create(lv_screen_active());
	lv_obj_add_event_cb(sw, event_handler, LV_EVENT_ALL, NULL);
}

void ui_create(void)
{
	lv_example_switch_1();
	lv_example_spinbox_1();
	voltage = lv_label_create(lv_screen_active());
	current = lv_label_create(lv_screen_active());
	power = lv_label_create(lv_screen_active());
	energy = lv_label_create(lv_screen_active());
	temperature = lv_label_create(lv_screen_active());
}

void ui_update(void)
{
	const struct protect_measurements *m = protect_get_measurements();
	uint16_t urms = m->urms_cv;
	lv_label_set_text_fmt(voltage, "Voltage: %u.%02u V", urms / 100, urms % 100);
	uint16_t temp = m->temp_dc;
	lv_label_set_text_fmt(temperature, "Temp: %u.%u °C", temp / 10, temp % 10);
	uint16_t irms = m->irms_ma;
	lv_label_set_text_fmt(current, "Current: %u.%03u A", irms / 1000, irms % 1000);
	int16_t pmean = m->power_w;
	lv_label_set_text_fmt(power, "Power: %d W", pmean);
	uint64_t etot = m->energy; /* 3200 pulses/kWh, 0.1 pulse resolution */
	lv_label_set_text_fmt(energy, "Energy: %llu.%03u kWh", etot / 32000, (unsigned)(etot % 32000) / 32);
}
