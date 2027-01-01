#include "ui.h"
#include "data.h"
#include <lvgl.h>

/* Functional UI bound to the data store: every widget shows a subject and
 * writes back through data_write(), so the display stays in sync with
 * changes made over the link. */

/* Format an entity value with its unit, e.g. "230.12 V" or "C2". */
static void format_value(char *buf, size_t size, enum data_id id, int32_t v)
{
	const struct data_entity *e = data_entity(id);

	switch (e->type) {
	case DATA_TYPE_ENUM:
		lv_snprintf(buf, size, "%s",
		            v >= 0 && v < e->option_count ? e->options[v] : "?");
		break;
	case DATA_TYPE_BOOL:
		lv_snprintf(buf, size, "%s", v ? "On" : "Off");
		break;
	case DATA_TYPE_INT: {
		if (e->decimals == 0) {
			lv_snprintf(buf, size, "%ld %s", (long)v, e->unit);
			break;
		}
		int32_t scale = 1;
		for (unsigned i = 0; i < e->decimals; i++) {
			scale *= 10;
		}
		uint32_t a = v < 0 ? -(uint32_t)v : (uint32_t)v;
		lv_snprintf(buf, size, "%s%lu.%0*lu %s", v < 0 ? "-" : "",
		            (unsigned long)(a / scale), (int)e->decimals,
		            (unsigned long)(a % scale), e->unit);
		break;
	}
	default:
		buf[0] = '\0';
		break;
	}
}

/* A label showing "<prefix><value>" for one entity. */
struct label_binding {
	enum data_id id;
	const char *prefix;
};

static const struct label_binding measurement_labels[] = {
	{ DATA_VOLTAGE, "Voltage: " },
	{ DATA_CURRENT, "Current: " },
	{ DATA_POWER, "Power: " },
	{ DATA_SESSION_ENERGY, "Session: " },
	{ DATA_ENERGY_TOTAL, "Total: " },
	{ DATA_TEMPERATURE, "Temperature: " },
};

static void value_label_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	const struct label_binding *b = lv_observer_get_user_data(observer);
	char value[24];

	format_value(value, sizeof(value), b->id, lv_subject_get_int(subject));
	lv_label_set_text_fmt(lv_observer_get_target_obj(observer), "%s%s",
	                      b->prefix, value);
}

static void add_value_label(lv_obj_t *parent, const struct label_binding *b)
{
	lv_obj_t *label = lv_label_create(parent);
	/* Casting away const: LVGL's user data is a plain pointer. */
	lv_subject_add_observer_obj(data_subject(b->id), value_label_cb, label,
	                            (void *)b);
}

/* Shows the state and the error; tapping it clears a latched error. */
static void status_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)subject;
	char state[16];
	char error[24];

	format_value(state, sizeof(state), DATA_STATE, data_get(DATA_STATE));
	format_value(error, sizeof(error), DATA_ERROR, data_get(DATA_ERROR));
	lv_label_set_text_fmt(lv_observer_get_target_obj(observer),
	                      "State: %s\nError: %s", state, error);
}

static void status_clicked_cb(lv_event_t *e)
{
	(void)e;
	data_write(DATA_CLEAR_ERROR, 1);
}

/* Shows the offered current and why it is limited. */
static void offered_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)subject;
	char offered[16];
	char reason[16];

	format_value(offered, sizeof(offered), DATA_OFFERED_CURRENT,
	             data_get(DATA_OFFERED_CURRENT));
	format_value(reason, sizeof(reason), DATA_LIMIT_REASON,
	             data_get(DATA_LIMIT_REASON));
	lv_label_set_text_fmt(lv_observer_get_target_obj(observer),
	                      "Offered: %s\nLimited by: %s", offered, reason);
}

/* A row with a caption and a spinbox with -/+ buttons for an INT entity.
 * Each button press changes the value by 1 in the integer digit. */
static void spinbox_changed_cb(lv_event_t *e)
{
	lv_obj_t *spinbox = lv_event_get_target_obj(e);
	enum data_id id = (enum data_id)(uintptr_t)lv_event_get_user_data(e);

	data_write(id, lv_spinbox_get_value(spinbox));
}

static void spinbox_step_cb(lv_event_t *e)
{
	lv_event_code_t code = lv_event_get_code(e);
	lv_obj_t *spinbox = lv_event_get_user_data(e);
	lv_obj_t *btn = lv_event_get_target_obj(e);

	if (code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_LONG_PRESSED_REPEAT) {
		if (lv_obj_get_index(btn) == 0) {
			lv_spinbox_decrement(spinbox);
		} else {
			lv_spinbox_increment(spinbox);
		}
	}
}

static void spinbox_observer_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	lv_obj_t *spinbox = lv_observer_get_target_obj(observer);
	int32_t v = lv_subject_get_int(subject);

	if (lv_spinbox_get_value(spinbox) != v) {
		lv_spinbox_set_value(spinbox, v);
	}
}

static void add_spinbox_row(lv_obj_t *parent, const char *caption, enum data_id id)
{
	const struct data_entity *e = data_entity(id);

	lv_obj_t *label = lv_label_create(parent);
	lv_label_set_text_fmt(label, "%s (%s)", caption, e->unit);

	lv_obj_t *row = lv_obj_create(parent);
	lv_obj_remove_style_all(row);
	lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
	                      LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_column(row, 6, 0);

	lv_obj_t *minus = lv_button_create(row);
	lv_obj_t *spinbox = lv_spinbox_create(row);
	lv_obj_t *plus = lv_button_create(row);

	/* Values like 25.0: three digits, one decimal. */
	lv_spinbox_set_digit_count(spinbox, 3);
	lv_spinbox_set_dec_point_pos(spinbox, 2);
	lv_spinbox_set_range(spinbox, e->min, e->max);
	lv_spinbox_set_step(spinbox, 10);
	lv_obj_set_width(spinbox, 70);
	lv_obj_add_event_cb(spinbox, spinbox_changed_cb, LV_EVENT_VALUE_CHANGED,
	                    (void *)(uintptr_t)id);
	lv_subject_add_observer_obj(data_subject(id), spinbox_observer_cb, spinbox, NULL);

	lv_obj_update_layout(spinbox);
	int32_t h = lv_obj_get_height(spinbox);
	lv_obj_set_size(minus, h, h);
	lv_obj_set_style_bg_image_src(minus, LV_SYMBOL_MINUS, 0);
	lv_obj_add_event_cb(minus, spinbox_step_cb, LV_EVENT_ALL, spinbox);
	lv_obj_set_size(plus, h, h);
	lv_obj_set_style_bg_image_src(plus, LV_SYMBOL_PLUS, 0);
	lv_obj_add_event_cb(plus, spinbox_step_cb, LV_EVENT_ALL, spinbox);
}

static void setup_column(lv_obj_t *obj)
{
	lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(obj, 4, 0);
	lv_obj_set_style_pad_all(obj, 6, 0);
}

static void create_status_tab(lv_obj_t *tab)
{
	setup_column(tab);

	lv_obj_t *status = lv_label_create(tab);
	lv_obj_set_clickable(status, true);
	lv_obj_add_event_cb(status, status_clicked_cb, LV_EVENT_CLICKED, NULL);
	lv_subject_add_observer_obj(data_subject(DATA_STATE), status_cb, status, NULL);
	lv_subject_add_observer_obj(data_subject(DATA_ERROR), status_cb, status, NULL);

	lv_obj_t *offered = lv_label_create(tab);
	lv_subject_add_observer_obj(data_subject(DATA_OFFERED_CURRENT), offered_cb,
	                            offered, NULL);
	lv_subject_add_observer_obj(data_subject(DATA_LIMIT_REASON), offered_cb,
	                            offered, NULL);

	lv_obj_t *row = lv_obj_create(tab);
	lv_obj_remove_style_all(row);
	lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
	                      LV_FLEX_ALIGN_CENTER);
	lv_label_set_text(lv_label_create(row), "Charging enabled");
	lv_obj_t *sw = lv_switch_create(row);
	lv_obj_bind_checked(sw, data_subject(DATA_CHARGE_ENABLE));

	add_spinbox_row(tab, "Current limit", DATA_CURRENT_LIMIT);

	for (unsigned i = 0; i < sizeof(measurement_labels) / sizeof(measurement_labels[0]); i++) {
		add_value_label(tab, &measurement_labels[i]);
	}
}

static void usb_update_confirm_cb(lv_event_t *e)
{
	lv_obj_t *msgbox = lv_event_get_user_data(e);

	/* The display keeps running while a charge is stopped, which can take
	 * a few seconds, so say what is going on. */
	lv_obj_clean(lv_msgbox_get_content(msgbox));
	/* Hidden rather than deleted: the pressed button is in it. */
	lv_obj_set_hidden(lv_msgbox_get_footer(msgbox), true);
	lv_msgbox_add_text(msgbox, "Stopping any charge and restarting into "
	                           "USB update mode...");
	data_write(DATA_USB_UPDATE, 1);
}

static void usb_update_cancel_cb(lv_event_t *e)
{
	lv_msgbox_close(lv_event_get_user_data(e));
}

static void usb_update_clicked_cb(lv_event_t *e)
{
	(void)e;
	lv_obj_t *msgbox = lv_msgbox_create(NULL);
	lv_obj_set_width(msgbox, LV_PCT(90));
	lv_msgbox_add_title(msgbox, "USB firmware update");
	lv_msgbox_add_text(msgbox, "Stops any charge and restarts into ST's "
	                           "USB bootloader. Flash with dfu-util through "
	                           "the external USB port. The display does "
	                           "not update until the charger restarts.");
	lv_obj_t *cancel = lv_msgbox_add_footer_button(msgbox, "Cancel");
	lv_obj_add_event_cb(cancel, usb_update_cancel_cb, LV_EVENT_CLICKED, msgbox);
	lv_obj_t *restart = lv_msgbox_add_footer_button(msgbox, "Restart");
	lv_obj_add_event_cb(restart, usb_update_confirm_cb, LV_EVENT_CLICKED, msgbox);
}

static void create_settings_tab(lv_obj_t *tab)
{
	setup_column(tab);

	add_spinbox_row(tab, "Fallback current", DATA_FALLBACK_CURRENT);
	lv_obj_t *help = lv_label_create(tab);
	lv_obj_set_width(help, LV_PCT(100));
	lv_label_set_long_mode(help, LV_LABEL_LONG_MODE_WRAP);
	lv_label_set_text(help, "Used as the current limit at startup, and as a "
	                        "cap if the link to Home Assistant is lost.");

	lv_obj_t *usb = lv_button_create(tab);
	lv_obj_set_style_margin_top(usb, 12, 0);
	lv_label_set_text(lv_label_create(usb), "USB firmware update");
	lv_obj_add_event_cb(usb, usb_update_clicked_cb, LV_EVENT_CLICKED, NULL);
}

void ui_create(void)
{
	lv_obj_t *tabview = lv_tabview_create(lv_screen_active());
	lv_tabview_set_tab_bar_position(tabview, LV_DIR_BOTTOM);
	lv_tabview_set_tab_bar_size(tabview, 36);

	create_status_tab(lv_tabview_add_tab(tabview, "Status"));
	create_settings_tab(lv_tabview_add_tab(tabview, "Settings"));
}
