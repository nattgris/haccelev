#include "analog.h"
#include "meter.h"
#include <lvgl.h>

static lv_obj_t *spinbox;
static lv_obj_t *voltage;
static lv_obj_t *temperature;
static lv_obj_t *pilot;
static lv_obj_t *touch;

static void lv_spinbox_increment_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_SHORT_CLICKED || code  == LV_EVENT_LONG_PRESSED_REPEAT) {
        lv_spinbox_increment(spinbox);
    }
}

static void lv_spinbox_decrement_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT) {
        lv_spinbox_decrement(spinbox);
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

    int32_t h = lv_obj_get_height(spinbox);

    lv_obj_t * btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn, h, h);
    lv_obj_align_to(btn, spinbox, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_obj_set_style_bg_image_src(btn, LV_SYMBOL_PLUS, 0);
    lv_obj_add_event_cb(btn, lv_spinbox_increment_event_cb, LV_EVENT_ALL,  NULL);

    btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn, h, h);
    lv_obj_align_to(btn, spinbox, LV_ALIGN_OUT_LEFT_MID, -5, 0);
    lv_obj_set_style_bg_image_src(btn, LV_SYMBOL_MINUS, 0);
    lv_obj_add_event_cb(btn, lv_spinbox_decrement_event_cb, LV_EVENT_ALL, NULL);
}

void ui_create(void)
{
	lv_example_spinbox_1();
	voltage = lv_label_create(lv_screen_active());
	lv_obj_align_to(voltage, spinbox, LV_ALIGN_OUT_BOTTOM_LEFT, -20, 5);
	temperature = lv_label_create(lv_screen_active());
	lv_obj_align_to(temperature, voltage, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
	pilot = lv_label_create(lv_screen_active());
	lv_obj_align_to(pilot, temperature, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
	touch = lv_label_create(lv_screen_active());
	lv_obj_align_to(touch, pilot, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
}

void ui_update(void)
{
	uint16_t urms = meter_get_urms();
	lv_label_set_text_fmt(voltage, "Voltage: %u.%02u V", urms / 100, urms % 100);
	uint16_t temp = analog_get_temp();
	lv_label_set_text_fmt(temperature, "Temp: %u.%u °C", temp / 10, temp % 10);
	const struct analog_pilot_data *cp = analog_get_pilot();
	lv_label_set_text_fmt(pilot, "Pilot: %d / %d mV", cp->pos, cp->neg);
	const struct analog_touch_data *t = analog_get_touch();
	lv_label_set_text_fmt(touch, "Touch: %u / x:%u y:%u", t->d, t->x * 240 / 65536, (65535 - t->y) * 320 / 65536);
}
