/*
 * korz-epaper: status screen for the e-paper.
 *
 *   top row   : output (USB / Bluetooth state), profile (USB or BLE 1..5), battery
 *   middle    : the layers engraved on a sphere, with the volume arc around it (korz-media);
 *               while calculator mode is on (korz-calc) the calculator panel instead
 *   bottom    : the two keyboard halves, with keys when connected, dotted when not (dongle)
 *
 * The top-row widgets come from HellTM's custom widgets (MIT), ported to the LVGL 9 API.
 * A widget redraws only when its picture really changes, so battery reports do not refresh
 * the panel. Positions: epd_layout.h. Icons: epd_icons.c (tools/gen_icons.py).
 * Use with CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y.
 */
#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/battery.h>
#include <zmk/usb.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/keymap.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/position_state_changed.h>

#if IS_ENABLED(CONFIG_KORZ_MEDIA_VOLUME)
#include <korz/media.h>
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
#include <korz/calc.h>
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
#include <korz/conn.h>
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
#include <korz/caliper.h>
#endif

#include "epd_icons.h"
#include "epd_defaults.h" /* also reads config/epd_tune_config.h */
#if IS_ENABLED(CONFIG_KORZ_EPD_TEMP)
#include "epd_temp.h"
#endif
#include "epd_layout.h"
#if IS_ENABLED(CONFIG_KORZ_EPD_SIDES)
#include <zmk/split/transport/central.h>
#endif
#include "epd_refresh.h"
#if IS_ENABLED(CONFIG_KORZ_EPD_BUDDY)
void epd_buddy_create(lv_obj_t *screen);
#endif

static lv_obj_t *battery_obj;
static lv_obj_t *output_obj;
static lv_obj_t *profile_obj;
static lv_obj_t *layer_obj;
static lv_obj_t *arc_obj;
static lv_obj_t *half_l_obj;
static lv_obj_t *half_r_obj;
#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
static lv_obj_t *cal_obj;
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC) || IS_ENABLED(CONFIG_KORZ_EPD_CONN)
LV_FONT_DECLARE(epd_font_calc);     /* 8 x 16 pixel font (GNU Unifont), ASCII only */
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
LV_FONT_DECLARE(epd_font_calc_big);  /* bold, 14 x 24: the line being edited, converter numbers */
LV_FONT_DECLARE(epd_font_calc_list); /* the same 23 px, regular weight: the drop-down list */
LV_FONT_DECLARE(epd_font_calc_mid);  /* 12 x 21: results and the converter group */
static lv_obj_t *calc_obj;
#endif

/* only touch LVGL when the picture changes: a changed picture is a panel refresh */
static void show(lv_obj_t *obj, const lv_image_dsc_t *img)
{
	if (lv_image_get_src(obj) != (const void *)img) {
		epd_refresh_touch(obj); /* where it was ... */
		lv_image_set_src(obj, img);
		epd_refresh_touch(obj); /* ... and where it is now */
		epd_refresh_note();
	}
}

/* ---- battery ---- */

struct battery_state {
	uint8_t level;
	bool usb_present;
};

static void battery_update(struct battery_state s)
{
	if (s.usb_present) {
		show(battery_obj, &EPD_ICON_BAT_CHARGING_IMG);
		return;
	}
	for (int i = 0; i < 16; i++) {
		if (s.level >= epd_bat_level_min[i] || i == 15) {
			show(battery_obj, epd_bat_level_icon[i]);
			return;
		}
	}
}

static struct battery_state battery_get_state(const zmk_event_t *eh)
{
	const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);

	return (struct battery_state){
		.level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
		.usb_present = zmk_usb_is_powered(),
#endif
	};
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_battery, struct battery_state, battery_update,
			    battery_get_state)
ZMK_SUBSCRIPTION(epd_widget_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(epd_widget_battery, zmk_usb_conn_state_changed);
#endif

/* ---- output (where the keystrokes go) ---- */

struct output_state {
	struct zmk_endpoint_instance selected_endpoint;
	bool profile_connected;
	bool profile_bonded;
};

static void output_update(struct output_state s)
{
	switch (s.selected_endpoint.transport) {
	case ZMK_TRANSPORT_USB:
		show(output_obj, &EPD_ICON_OUT_USB_IMG);
		break;
	case ZMK_TRANSPORT_BLE:
		if (!s.profile_bonded) {
			show(output_obj, &EPD_ICON_OUT_BLE_ADV_IMG);
		} else if (s.profile_connected) {
			show(output_obj, &EPD_ICON_OUT_BLE_CONN_IMG);
		} else {
			show(output_obj, &EPD_ICON_OUT_BLE_DISC_IMG);
		}
		break;
	}
}

static struct output_state output_get_state(const zmk_event_t *eh)
{
	return (struct output_state){
		.selected_endpoint = zmk_endpoint_get_selected(),
		.profile_connected = zmk_ble_active_profile_is_connected(),
		.profile_bonded = !zmk_ble_active_profile_is_open(),
	};
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_output, struct output_state, output_update, output_get_state)
ZMK_SUBSCRIPTION(epd_widget_output, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(epd_widget_output, zmk_usb_conn_state_changed);
#endif
#if defined(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(epd_widget_output, zmk_ble_active_profile_changed);
#endif

/* ---- profile (USB or Bluetooth profile 1..5) ---- */

struct profile_state {
	struct zmk_endpoint_instance selected_endpoint;
	uint8_t index;
};

static void profile_update(struct profile_state s)
{
	if (s.selected_endpoint.transport == ZMK_TRANSPORT_USB) {
		show(profile_obj, &EPD_ICON_PROF_USB_IMG);
	} else if (s.index < 5) {
		show(profile_obj, epd_prof_ble_icon[s.index]);
	} else {
		show(profile_obj, &EPD_ICON_PROF_UNKNOWN_IMG);
	}
}

static struct profile_state profile_get_state(const zmk_event_t *eh)
{
	return (struct profile_state){
		.selected_endpoint = zmk_endpoint_get_selected(),
		.index = zmk_ble_active_profile_index(),
	};
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_profile, struct profile_state, profile_update,
			    profile_get_state)
ZMK_SUBSCRIPTION(epd_widget_profile, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(epd_widget_profile, zmk_usb_conn_state_changed);
#endif
#if defined(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(epd_widget_profile, zmk_ble_active_profile_changed);
#endif

/* ---- layer: the layers engraved on a sphere; the active one faces the viewer ---- */

struct layer_state {
	uint8_t index;
};

static void layer_update(struct layer_state s)
{
	/* layers 0..3 = BASE, NUMB, MOUSE, FUNC; any other layer shows the empty sphere */
	show(layer_obj, s.index < 4 ? epd_sphere_icon[s.index] : &EPD_ICON_SPHERE_UNKNOWN_IMG);
}

static struct layer_state layer_get_state(const zmk_event_t *eh)
{
	return (struct layer_state){.index = zmk_keymap_highest_layer_active()};
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_layer, struct layer_state, layer_update, layer_get_state)
ZMK_SUBSCRIPTION(epd_widget_layer, zmk_layer_state_changed);

#if IS_ENABLED(CONFIG_KORZ_MEDIA_VOLUME)
/* ---- volume: 7 segments around the sphere, counted by korz-media (an estimate) ---- */

struct volume_state {
	uint8_t level; /* 0..7 filled segments */
	bool muted;
};

static void volume_update(struct volume_state s)
{
	show(arc_obj, s.muted ? &EPD_ICON_ARC_MUTED_IMG : epd_arc_icon[s.level]);
}

static struct volume_state volume_get_state(const zmk_event_t *eh)
{
	int level = ((int)korz_media_volume() * 7 + 99) / 100; /* rounds up: 1 % already shows one */

	return (struct volume_state){.level = MIN(level, 7), .muted = korz_media_muted()};
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_volume, struct volume_state, volume_update,
			    volume_get_state)
ZMK_SUBSCRIPTION(epd_widget_volume, korz_media_changed);
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_SIDES)
/* ---- halves: which half of the keyboard is connected to the dongle ---- */

#define MAX_SLOTS 4
#define SIDE_UNKNOWN (-1)
static int8_t slot_side[MAX_SLOTS] = {SIDE_UNKNOWN, SIDE_UNKNOWN, SIDE_UNKNOWN, SIDE_UNKNOWN};
static uint8_t sides_shown = 0xFF; /* bit 0 left, bit 1 right, side not known yet: both shown */

/* Corne positions: columns 0..5 of each row are the left half, thumbs 36..38 are the left */
static bool position_is_left(uint32_t pos)
{
	return pos < 36 ? (pos % 12) < 6 : pos < 39;
}

/* A key pressed on a half tells us which half is behind that connection slot. */
static int on_position(const zmk_event_t *eh)
{
	const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

	if (ev != NULL && ev->source < MAX_SLOTS) {
		slot_side[ev->source] = position_is_left(ev->position) ? 0 : 1;
	}
	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(epd_sides_position, on_position);
ZMK_SUBSCRIPTION(epd_sides_position, zmk_position_state_changed);

static uint8_t dbg_up_mask; /* connection slots the central reports as connected (for the log) */
static int dbg_count;

static uint8_t sides_connected(void)
{
	bool up[MAX_SLOTS] = {false};
	uint8_t ids[8];
	int count = 0;

	STRUCT_SECTION_FOREACH(zmk_split_transport_central, t) {
		if (t->api->get_available_source_ids == NULL) {
			continue;
		}
		int n = t->api->get_available_source_ids(ids);

		for (int i = 0; i < n && i < (int)ARRAY_SIZE(ids); i++) {
			if (ids[i] < MAX_SLOTS && !up[ids[i]]) {
				up[ids[i]] = true;
				count++;
			}
		}
	}

	uint8_t mask = 0;
	int unknown = 0;

	dbg_count = count;
	dbg_up_mask = 0;
	for (int i = 0; i < MAX_SLOTS; i++) {
		dbg_up_mask |= up[i] ? BIT(i) : 0;
	}

	/* A half that drops gets its own slot back when it returns, so what we learned stays valid
	   while the other half is still connected. Forget it only when both are gone. */
	if (count == 0) {
		for (int i = 0; i < MAX_SLOTS; i++) {
			slot_side[i] = SIDE_UNKNOWN;
		}
	}

	int known_gone = SIDE_UNKNOWN; /* side of a slot that is known but not connected */

	for (int i = 0; i < MAX_SLOTS; i++) {
		if (!up[i]) {
			if (slot_side[i] != SIDE_UNKNOWN) {
				known_gone = slot_side[i];
			}
		} else if (slot_side[i] != SIDE_UNKNOWN) {
			mask |= 1 << slot_side[i];
		} else {
			unknown++;
		}
	}
	if (unknown > 0) {
		if (count >= 2) {
			mask = 0x03; /* both halves are connected, whichever slot is which */
		} else if (known_gone != SIDE_UNKNOWN) {
			mask = 1 << (1 - known_gone); /* the other half is gone, so this one is the rest */
		} else if (mask == 0) {
			mask = 0x03; /* one half, side not known yet: show both until a key is pressed */
		}
	}
	return mask;
}

static void sides_apply(uint8_t mask)
{
	if (mask == sides_shown) {
		return;
	}
	sides_shown = mask;
	show(half_l_obj, (mask & 0x01) ? &EPD_ICON_HALF_L_ON_IMG : &EPD_ICON_HALF_L_OFF_IMG);
	show(half_r_obj, (mask & 0x02) ? &EPD_ICON_HALF_R_ON_IMG : &EPD_ICON_HALF_R_OFF_IMG);
}

static void sides_poll_fn(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(sides_poll_work, sides_poll_fn);

static void sides_poll_fn(struct k_work *work)
{
	static uint8_t last_mask = 0xEE;
	static int polls;
	uint8_t mask = sides_connected();

	/* log when anything changes, and every 10 s to show the poll is alive */
	if (mask != last_mask || (++polls % 20) == 0) {
		LOG_INF("sides: connected slots 0x%02x (%d), side of slot 0..3 = %d %d %d %d, shown 0x%02x",
			dbg_up_mask, dbg_count, slot_side[0], slot_side[1], slot_side[2], slot_side[3],
			mask);
		last_mask = mask;
	}
	sides_apply(mask);
	k_work_reschedule_for_queue(zmk_display_work_q(), &sides_poll_work,
				    K_MSEC(EPD_SIDES_POLL_MS));
}
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CALC) || IS_ENABLED(CONFIG_KORZ_EPD_CONN)
/* ---- helpers of the full-screen windows (calculator, connections) ---- */

static void set_hidden(lv_obj_t *obj, bool hidden)
{
	if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != hidden) {
		if (hidden) {
			lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
		} else {
			lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
		}
	}
}

/* only a text that really changes redraws (and refreshes the panel) */
static bool set_text(lv_obj_t *label, const char *text)
{
	if (strcmp(lv_label_get_text(label), text) == 0) {
		return false;
	}
	epd_refresh_touch(label);
	lv_label_set_text(label, text);
	epd_refresh_touch(label);
	return true;
}

static lv_obj_t *calc_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, bool black)
{
	lv_obj_t *o = lv_obj_create(parent);

	lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, w, h);
	lv_obj_set_style_bg_color(o, black ? lv_color_black() : lv_color_white(), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_width(o, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(o, 0, LV_PART_MAIN);
	lv_obj_set_style_pad_all(o, 0, LV_PART_MAIN);
	return o;
}

static lv_obj_t *calc_label(lv_obj_t *parent, const lv_font_t *font, lv_text_align_t align,
			    int32_t x, int32_t y, int32_t w, bool white)
{
	lv_obj_t *l = lv_label_create(parent);

	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
	lv_label_set_text(l, "");
	lv_obj_set_style_text_font(l, font, LV_PART_MAIN);
	lv_obj_set_style_text_color(l, white ? lv_color_white() : lv_color_black(), LV_PART_MAIN);
	lv_obj_set_style_text_align(l, align, LV_PART_MAIN);
	lv_obj_set_width(l, w);
	lv_obj_set_pos(l, x, y);
	return l;
}

#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
/* ---- calculator: the whole screen while calculator mode is on, like a Casio Run-Mat screen:
 * a status bar, the last calculations (expression left in 16 px, result right in 20 px) with a
 * scroll marker on the right edge, and the line being edited in bold 23 px at the bottom, 14
 * columns of 14 px. The unit converter is a second full-screen window over it. ---- */

#define CALC_COLS 25  /* 8 px columns: status bar and expressions */
#define CALC_LCOLS 14 /* 14 px columns: the edit line */

static lv_obj_t *calc_status_bar, *calc_status_l, *calc_status_r;
static struct {
	lv_obj_t *box, *expr, *val;
	bool sel; /* drawn inverted */
} calc_row[EPD_CALC_ROWS];
static lv_obj_t *calc_line, *calc_cursor, *calc_track, *calc_thumb;
static int calc_win;                   /* first column of the edit line that is shown */
static int calc_off;                   /* history line at the bottom of the list */
static int calc_cx = -1, calc_cw = -1; /* where the cursor is drawn now */
static int calc_ty = -1, calc_th = -1; /* where the scroll thumb is drawn now */

/* the converter window: the group, then two lines of number and unit */
enum { CVW_GROUP, CVW_NUM0, CVW_UNIT0, CVW_NUM1, CVW_UNIT1, CVW_COUNT };
static lv_obj_t *conv_obj, *conv_hint;
static struct {
	lv_obj_t *box, *label;
	bool inv;
} conv_f[CVW_COUNT];

/* the drop-down list: 5 rows of 31 px in a box on the left, the centre row is the selection */
#define LIST_X 0
#define LIST_Y 20                    /* 80% of the height, centred: 20 .. 180 */
#define LIST_W 150                   /* 75% of the width */
#define LIST_H 160
#define LIST_ROWS 5
#define LIST_ROW_H 31
static lv_obj_t *list_obj, *list_band;
static struct {
	lv_obj_t *label;
	bool bold;
} list_row[LIST_ROWS];

/* a text longer than the screen ends with a ~ */
static void fit(char *s)
{
	if (strlen(s) > CALC_COLS) {
		s[CALC_COLS - 1] = '~';
		s[CALC_COLS] = '\0';
	}
}

/* a box with its label drawn inverted (white on black) or not; true = something changed */
static bool conv_field(int i, const char *text, bool inv)
{
	bool changed = set_text(conv_f[i].label, text);

	if (inv != conv_f[i].inv) {
		conv_f[i].inv = inv;
		lv_obj_set_style_bg_color(conv_f[i].box, inv ? lv_color_black() : lv_color_white(),
					  LV_PART_MAIN);
		lv_obj_set_style_text_color(conv_f[i].label, inv ? lv_color_white() : lv_color_black(),
					    LV_PART_MAIN);
		epd_refresh_touch(conv_f[i].box);
		changed = true;
	}
	return changed;
}

static bool conv_update(const struct korz_calc_view *v)
{
	char t[40];
	bool changed = false;

	snprintf(t, sizeof(t), "< %s >", v->conv_group_name);
	changed |= conv_field(CVW_GROUP, t, v->conv_focus == 0);
	for (int r = 0; r < 2; r++) {
		changed |= conv_field(CVW_NUM0 + 2 * r, v->conv_txt[r], v->conv_focus == 1 + 2 * r);
		snprintf(t, sizeof(t), "< %s >", v->conv_unit[r]);
		changed |= conv_field(CVW_UNIT0 + 2 * r, t, v->conv_focus == 2 + 2 * r);
	}

	/* the drop-down list: names right aligned, the centre one selected (white on black), the
	 * unit the other line uses in bold and underlined: it is shown but is skipped */
	if (v->conv_list != !lv_obj_has_flag(list_obj, LV_OBJ_FLAG_HIDDEN)) {
		epd_refresh_touch(list_obj);
		set_hidden(list_obj, !v->conv_list);
		epd_refresh_touch(list_obj);
		changed = true;
	}
	if (v->conv_list) {
		for (int k = 0; k < LIST_ROWS; k++) {
			int i = v->conv_list_sel + k - LIST_ROWS / 2;
			bool blocked = false;

			if (i < 0 || i >= v->conv_list_n || !korz_calc_get_conv_item(i, t, sizeof(t), &blocked)) {
				t[0] = '\0';
			}
			if (blocked != list_row[k].bold) {
				list_row[k].bold = blocked;
				lv_obj_set_style_text_font(list_row[k].label,
							   blocked ? &epd_font_calc_big : &epd_font_calc_list,
							   LV_PART_MAIN);
				lv_obj_set_style_text_decor(list_row[k].label,
							    blocked ? LV_TEXT_DECOR_UNDERLINE : LV_TEXT_DECOR_NONE,
							    LV_PART_MAIN);
				epd_refresh_touch(list_row[k].label);
				changed = true;
			}
			changed |= set_text(list_row[k].label, t);
		}
	}
	return changed;
}

static void calc_update(struct korz_calc_view v)
{
	bool was_active = !lv_obj_has_flag(calc_obj, LV_OBJ_FLAG_HIDDEN);
	bool changed = v.active != was_active;
	bool conv_was = !lv_obj_has_flag(conv_obj, LV_OBJ_FLAG_HIDDEN);
	char t[CALC_COLS * 8], e[96], r[24];

	if (v.active) {
		/* status bar: DEG INS 2nd M C PASS                 3/10 */
		snprintf(t, sizeof(t), "%s %s%s%s%s%s", v.deg ? "DEG" : "RAD", v.insert ? "INS" : "OVR",
			 v.second ? " 2nd" : "", v.has_mem ? " M" : "", v.has_cal ? " C" : "",
			 v.pass ? " PASS" : "");
		changed |= set_text(calc_status_l, t);
		if (v.sel >= 0) {
			snprintf(t, sizeof(t), "%d/%d", v.sel + 1, v.hist_n);
		} else {
			t[0] = '\0';
		}
		changed |= set_text(calc_status_r, t);

		/* history: scrolls only as far as it takes to keep the picked line in view */
		if (v.sel < 0) {
			calc_off = 0;
		} else if (v.sel < calc_off) {
			calc_off = v.sel;
		} else if (v.sel >= calc_off + EPD_CALC_ROWS) {
			calc_off = v.sel - EPD_CALC_ROWS + 1;
		}
		if (calc_off > MAX(0, v.hist_n - EPD_CALC_ROWS)) {
			calc_off = MAX(0, v.hist_n - EPD_CALC_ROWS);
		}
		for (int k = 0; k < EPD_CALC_ROWS; k++) {
			bool have = korz_calc_get_hist(calc_off + k, e, sizeof(e), r, sizeof(r));
			bool sel = have && v.sel == calc_off + k;

			if (have) {
				fit(e);
			} else {
				e[0] = r[0] = '\0';
			}
			bool row_changed = set_text(calc_row[k].expr, e);

			row_changed |= set_text(calc_row[k].val, r);
			if (sel != calc_row[k].sel) {
				calc_row[k].sel = sel;
				lv_color_t bg = sel ? lv_color_black() : lv_color_white();
				lv_color_t fg = sel ? lv_color_white() : lv_color_black();

				lv_obj_set_style_bg_color(calc_row[k].box, bg, LV_PART_MAIN);
				lv_obj_set_style_text_color(calc_row[k].expr, fg, LV_PART_MAIN);
				lv_obj_set_style_text_color(calc_row[k].val, fg, LV_PART_MAIN);
				row_changed = true;
			}
			if (row_changed) {
				epd_refresh_touch(calc_row[k].box);
				changed = true;
			}
		}

		/* the scroll marker: a thumb on a thin track, only when there is more than fits */
		int th = -1, ty = -1;

		if (v.hist_n > EPD_CALC_ROWS) {
			int span = EPD_CALC_ROWS * EPD_CALC_ROW_H, more = v.hist_n - EPD_CALC_ROWS;

			th = MAX(8, span * EPD_CALC_ROWS / v.hist_n);
			ty = EPD_CALC_HIST_Y + (more - calc_off) * (span - th) / more;
		}
		if (th != calc_th || ty != calc_ty) {
			epd_refresh_touch(calc_track);
			calc_th = th;
			calc_ty = ty;
			set_hidden(calc_track, th < 0);
			set_hidden(calc_thumb, th < 0);
			if (th >= 0) {
				lv_obj_set_size(calc_thumb, 4, th);
				lv_obj_set_pos(calc_thumb, EPD_CALC_W - 4, ty);
			}
			epd_refresh_touch(calc_track);
			changed = true;
		}

		/* the line being edited (an error message replaces it until the next key) */
		bool show_cursor = !v.err && v.sel < 0;

		if (v.err) {
			snprintf(t, sizeof(t), "%s", v.value);
			calc_win = 0;
		} else {
			if (v.cursor_col < calc_win) {
				calc_win = v.cursor_col;
			} else if (v.cursor_col > calc_win + CALC_LCOLS - 1) {
				calc_win = v.cursor_col - (CALC_LCOLS - 1);
			}
			snprintf(t, sizeof(t), "%s", v.line + MIN(calc_win, (int)strlen(v.line)));
		}
		changed |= set_text(calc_line, t);

		int x = (v.cursor_col - calc_win) * 14, w = v.insert ? 2 : 14;
		int h = v.insert ? 24 : 3, y = EPD_CALC_LINE_Y + (v.insert ? 0 : 21);

		if (!show_cursor) {
			x = -1;
		}
		if (x != calc_cx || w != calc_cw) {
			epd_refresh_touch(calc_cursor);
			calc_cx = x;
			calc_cw = w;
			set_hidden(calc_cursor, x < 0);
			if (x >= 0) {
				lv_obj_set_size(calc_cursor, w, h);
				lv_obj_set_pos(calc_cursor, x, y);
			}
			epd_refresh_touch(calc_cursor);
			changed = true;
		}
	}

	/* the converter window over it */
	bool conv_on = v.active && v.conv_open;

	if (conv_on) {
		changed |= conv_update(&v);
	}
	if (conv_on != conv_was) {
		epd_refresh_touch(conv_obj); /* the whole screen changes */
		set_hidden(conv_obj, !conv_on);
		epd_refresh_touch(conv_obj);
		changed = true;
	}
	if (!changed) {
		return;
	}
	if (v.active != was_active) {
		epd_refresh_touch(calc_obj); /* the whole screen changes */
		set_hidden(calc_obj, !v.active);
		set_hidden(layer_obj, v.active);
		set_hidden(arc_obj, v.active);
		epd_refresh_touch(calc_obj);
	}
	epd_refresh_note();
}

static struct korz_calc_view calc_get_state(const zmk_event_t *eh)
{
	struct korz_calc_view v;

	korz_calc_get_view(&v);
	return v;
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_calc, struct korz_calc_view, calc_update, calc_get_state)
ZMK_SUBSCRIPTION(epd_widget_calc, korz_calc_changed);

/* a bordered field of the converter window; its label is centred or right aligned */
static void conv_make(int i, int32_t y, int32_t h, const lv_font_t *font, lv_text_align_t align)
{
	conv_f[i].box = calc_box(conv_obj, 2, y, EPD_CALC_W - 4, h, false);
	lv_obj_set_style_border_width(conv_f[i].box, 2, LV_PART_MAIN);
	lv_obj_set_style_border_color(conv_f[i].box, lv_color_black(), LV_PART_MAIN);
	int32_t lh = lv_font_get_line_height(font);

	conv_f[i].label = calc_label(conv_f[i].box, font, align, 4, (h - 4 - lh) / 2,
				     EPD_CALC_W - 4 - 4 - 8, false);
}

static void calc_create(lv_obj_t *screen)
{
	calc_obj = calc_box(screen, EPD_CALC_X, EPD_CALC_Y, EPD_CALC_W, EPD_CALC_H, false);

	calc_status_bar = calc_box(calc_obj, 0, 0, EPD_CALC_W, 16, true);
	calc_status_l = calc_label(calc_status_bar, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0, 0,
				   EPD_CALC_W, true);
	calc_status_r = calc_label(calc_status_bar, &epd_font_calc, LV_TEXT_ALIGN_RIGHT, 0, 0,
				   EPD_CALC_W, true);

	for (int k = 0; k < EPD_CALC_ROWS; k++) { /* k = 0 is the newest, next to the edit line */
		int y = EPD_CALC_HIST_Y + (EPD_CALC_ROWS - 1 - k) * EPD_CALC_ROW_H;

		calc_row[k].box = calc_box(calc_obj, 0, y, EPD_CALC_W - 6, EPD_CALC_ROW_H, false);
		calc_row[k].expr = calc_label(calc_row[k].box, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0, 0,
					      EPD_CALC_W - 6, false);
		calc_row[k].val = calc_label(calc_row[k].box, &epd_font_calc_mid, LV_TEXT_ALIGN_RIGHT, 0,
					     16, EPD_CALC_W - 6, false);
	}
	calc_track = calc_box(calc_obj, EPD_CALC_W - 3, EPD_CALC_HIST_Y, 2,
			      EPD_CALC_ROWS * EPD_CALC_ROW_H, true);
	calc_thumb = calc_box(calc_obj, EPD_CALC_W - 4, EPD_CALC_HIST_Y, 4, 8, true);
	lv_obj_add_flag(calc_track, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(calc_thumb, LV_OBJ_FLAG_HIDDEN);

	calc_box(calc_obj, 0, EPD_CALC_LINE_Y - 4, EPD_CALC_W, 2, true); /* a rule above the line */
	calc_line = calc_label(calc_obj, &epd_font_calc_big, LV_TEXT_ALIGN_LEFT, 0, EPD_CALC_LINE_Y,
			       EPD_CALC_W, false);
	calc_cursor = calc_box(calc_obj, 0, EPD_CALC_LINE_Y, 2, 24, true);
	lv_obj_add_flag(calc_cursor, LV_OBJ_FLAG_HIDDEN);

	lv_obj_add_flag(calc_obj, LV_OBJ_FLAG_HIDDEN);

	/* the converter window: group, upper number and unit, lower number and unit, a hint */
	conv_obj = calc_box(screen, EPD_CALC_X, EPD_CALC_Y, EPD_CALC_W, EPD_CALC_H, false);
	conv_make(CVW_GROUP, 2, 28, &epd_font_calc_mid, LV_TEXT_ALIGN_CENTER);
	conv_make(CVW_NUM0, 38, 34, &epd_font_calc_big, LV_TEXT_ALIGN_RIGHT);
	conv_make(CVW_UNIT0, 74, 26, &epd_font_calc, LV_TEXT_ALIGN_CENTER);
	conv_make(CVW_NUM1, 106, 34, &epd_font_calc_big, LV_TEXT_ALIGN_RIGHT);
	conv_make(CVW_UNIT1, 142, 26, &epd_font_calc, LV_TEXT_ALIGN_CENTER);
	conv_hint = calc_label(conv_obj, &epd_font_calc, LV_TEXT_ALIGN_CENTER, 0, 180, EPD_CALC_W, false);
	lv_label_set_text(conv_hint, "EXE use   SEND type");

	list_obj = calc_box(conv_obj, LIST_X, LIST_Y, LIST_W, LIST_H, false);
	lv_obj_set_style_border_width(list_obj, 2, LV_PART_MAIN);
	lv_obj_set_style_border_color(list_obj, lv_color_black(), LV_PART_MAIN);
	list_band = calc_box(list_obj, 0, (LIST_ROWS / 2) * LIST_ROW_H, LIST_W - 4, LIST_ROW_H, true);
	for (int k = 0; k < LIST_ROWS; k++) {
		int32_t lh = lv_font_get_line_height(&epd_font_calc_list);

		list_row[k].label = calc_label(list_obj, &epd_font_calc_list, LV_TEXT_ALIGN_RIGHT, 0,
					       k * LIST_ROW_H + (LIST_ROW_H - lh) / 2, LIST_W - 4 - 8,
					       k == LIST_ROWS / 2);
	}
	lv_obj_add_flag(list_obj, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(conv_obj, LV_OBJ_FLAG_HIDDEN);
}
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
/* ---- connections (korz-conn): the whole screen while it is on. A black title bar, up to 8 rows (the
 * hosts, the devices, or the menu) of 16 px with the cursor row inverted, a line for the name being
 * typed or a question or a message, and two lines of hints. Everything shown is decided by korz-conn
 * (struct korz_conn_view); this only draws it. ---- */

#define CONN_BAR_H 16
#define CONN_ROW_Y 18
#define CONN_ROW_H 16
#define CONN_LINE_Y (CONN_ROW_Y + KORZ_CONN_ROWS * CONN_ROW_H + 2) /* 148 */
#define CONN_HINT_Y 166

static lv_obj_t *conn_obj, *conn_title, *conn_line, *conn_hint[2];
static struct {
	lv_obj_t *box, *name, *state;
	bool sel;
} conn_row[KORZ_CONN_ROWS];

static void conn_update(struct korz_conn_view v)
{
	bool was = !lv_obj_has_flag(conn_obj, LV_OBJ_FLAG_HIDDEN);
	bool changed = v.open != was;

	if (v.open) {
		changed |= set_text(conn_title, v.title);
		for (int i = 0; i < KORZ_CONN_ROWS; i++) {
			bool have = i < v.rows_n;
			bool sel = have && i == v.sel;
			bool row_changed = set_text(conn_row[i].name, have ? v.rows[i].name : "");

			row_changed |= set_text(conn_row[i].state, have ? v.rows[i].state : "");
			if (sel != conn_row[i].sel) {
				conn_row[i].sel = sel;
				lv_color_t bg = sel ? lv_color_black() : lv_color_white();
				lv_color_t fg = sel ? lv_color_white() : lv_color_black();

				lv_obj_set_style_bg_color(conn_row[i].box, bg, LV_PART_MAIN);
				lv_obj_set_style_text_color(conn_row[i].name, fg, LV_PART_MAIN);
				lv_obj_set_style_text_color(conn_row[i].state, fg, LV_PART_MAIN);
				row_changed = true;
			}
			if (row_changed) {
				epd_refresh_touch(conn_row[i].box);
				changed = true;
			}
		}
		changed |= set_text(conn_line, v.line);
		changed |= set_text(conn_hint[0], v.hint[0]);
		changed |= set_text(conn_hint[1], v.hint[1]);
	}
	if (!changed) {
		return;
	}
	if (v.open != was) {
		epd_refresh_touch(conn_obj); /* the whole screen changes */
		set_hidden(conn_obj, !v.open);
		set_hidden(layer_obj, v.open);
		set_hidden(arc_obj, v.open);
		epd_refresh_touch(conn_obj);
	}
	epd_refresh_note();
}

static struct korz_conn_view conn_get_state(const zmk_event_t *eh)
{
	struct korz_conn_view v;

	korz_conn_get_view(&v);
	return v;
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_conn, struct korz_conn_view, conn_update, conn_get_state)
ZMK_SUBSCRIPTION(epd_widget_conn, korz_conn_changed);

static void conn_create(lv_obj_t *screen)
{
	conn_obj = calc_box(screen, EPD_CALC_X, EPD_CALC_Y, EPD_CALC_W, EPD_CALC_H, false);

	lv_obj_t *bar = calc_box(conn_obj, 0, 0, EPD_CALC_W, CONN_BAR_H, true);

	conn_title = calc_label(bar, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0, 0, EPD_CALC_W, true);
	for (int i = 0; i < KORZ_CONN_ROWS; i++) {
		conn_row[i].box = calc_box(conn_obj, 0, CONN_ROW_Y + i * CONN_ROW_H, EPD_CALC_W,
					   CONN_ROW_H, false);
		conn_row[i].name = calc_label(conn_row[i].box, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0, 0,
					      EPD_CALC_W, false);
		conn_row[i].state = calc_label(conn_row[i].box, &epd_font_calc, LV_TEXT_ALIGN_RIGHT, 0,
					       0, EPD_CALC_W, false);
	}
	calc_box(conn_obj, 0, CONN_LINE_Y - 2, EPD_CALC_W, 2, true); /* a rule above the line */
	conn_line = calc_label(conn_obj, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0, CONN_LINE_Y,
			       EPD_CALC_W, false);
	for (int i = 0; i < 2; i++) {
		conn_hint[i] = calc_label(conn_obj, &epd_font_calc, LV_TEXT_ALIGN_LEFT, 0,
					  CONN_HINT_Y + i * 17, EPD_CALC_W, false);
	}
	lv_obj_add_flag(conn_obj, LV_OBJ_FLAG_HIDDEN);
}
#endif

/* ---- the screen (200 x 200) ---- */

#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
/* ---- caliper: between the halves. Nothing while the bridge is off; dotted while it looks for
 * the device; solid when readings arrive; with a funnel on top when they go into the calculator ---- */

struct cal_state {
	bool enabled;
	enum korz_caliper_state state;
	bool to_calc;
};

#if EPD_ICON_CAL_BLINK_MS > 0
/* While the caliper is hunted (korz-conn) the search icon blinks: every EPD_ICON_CAL_BLINK_MS it is
 * hidden or shown again. Each blink is a panel update. */
static struct cal_state cal_last;
static bool cal_blink_off; /* blink phase: icon hidden */
static void cal_blink_fn(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(cal_blink_work, cal_blink_fn);
#endif

static void cal_update(struct cal_state st)
{
	const lv_image_dsc_t *img = NULL;

#if EPD_ICON_CAL_BLINK_MS > 0
	cal_last = st;
	if (st.enabled && st.state == KORZ_CALIPER_HUNTING) {
		if (k_work_delayable_busy_get(&cal_blink_work) == 0) {
			k_work_reschedule_for_queue(zmk_display_work_q(), &cal_blink_work,
						    K_MSEC(EPD_ICON_CAL_BLINK_MS));
		}
	} else {
		k_work_cancel_delayable(&cal_blink_work);
		cal_blink_off = false;
	}
#endif
	if (st.enabled && st.state != KORZ_CALIPER_RESTING) { /* resting: no icon */
		img = st.state != KORZ_CALIPER_READY ? &EPD_ICON_CAL_SEARCH_IMG
		      : st.to_calc                    ? &EPD_ICON_CAL_CALC_IMG
						      : &EPD_ICON_CAL_READY_IMG;
#if EPD_ICON_CAL_BLINK_MS > 0
		if (st.state == KORZ_CALIPER_HUNTING && cal_blink_off) {
			img = NULL;
		}
#endif
	}
	if (img == NULL) {
		if (!lv_obj_has_flag(cal_obj, LV_OBJ_FLAG_HIDDEN)) {
			epd_refresh_touch(cal_obj);
			lv_obj_add_flag(cal_obj, LV_OBJ_FLAG_HIDDEN);
			epd_refresh_note();
		}
		return;
	}
	if (lv_obj_has_flag(cal_obj, LV_OBJ_FLAG_HIDDEN)) {
		lv_obj_remove_flag(cal_obj, LV_OBJ_FLAG_HIDDEN);
		lv_image_set_src(cal_obj, img);
		epd_refresh_touch(cal_obj);
		epd_refresh_note();
		return;
	}
	if (lv_image_get_src(cal_obj) != (const void *)img) {
		show(cal_obj, img);
		epd_refresh_note();
	}
}

#if EPD_ICON_CAL_BLINK_MS > 0
static void cal_blink_fn(struct k_work *work)
{
	ARG_UNUSED(work);
	cal_blink_off = !cal_blink_off;
	cal_update(cal_last);
	/* cal_update() cannot schedule from inside this handler (a running work counts as busy) */
	if (cal_last.enabled && cal_last.state == KORZ_CALIPER_HUNTING) {
		k_work_reschedule_for_queue(zmk_display_work_q(), &cal_blink_work,
					    K_MSEC(EPD_ICON_CAL_BLINK_MS));
	}
}
#endif

static struct cal_state cal_get_state(const zmk_event_t *eh)
{
	struct cal_state st = {
		.enabled = korz_caliper_is_enabled(),
		.state = korz_caliper_state(),
	};
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
	struct korz_calc_view v;

	korz_calc_get_view(&v);
	st.to_calc = v.active && !v.pass; /* readings land in the calculator, not in the computer */
#endif
	return st;
}

ZMK_DISPLAY_WIDGET_LISTENER(epd_widget_cal, struct cal_state, cal_update, cal_get_state)
ZMK_SUBSCRIPTION(epd_widget_cal, korz_caliper_changed);
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
ZMK_SUBSCRIPTION(epd_widget_cal, korz_calc_changed);
#endif
#endif

lv_obj_t *zmk_display_status_screen(void)
{
	lv_obj_t *screen = lv_obj_create(NULL);

	/* black on white, whatever theme is active */
	lv_obj_set_style_bg_color(screen, lv_color_white(), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

	output_obj = lv_image_create(screen);
	profile_obj = lv_image_create(screen);
	battery_obj = lv_image_create(screen);
	layer_obj = lv_image_create(screen);
	arc_obj = lv_image_create(screen); /* after the sphere: drawn over it, white is see-through */
	half_l_obj = lv_image_create(screen);
	half_r_obj = lv_image_create(screen);
#if IS_ENABLED(CONFIG_KORZ_EPD_TEMP)
	epd_temp_create(screen); /* before the calculator, which covers it when shown */
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
	cal_obj = lv_image_create(screen);
	lv_image_set_src(cal_obj, &EPD_ICON_CAL_SEARCH_IMG);
	lv_obj_add_flag(cal_obj, LV_OBJ_FLAG_HIDDEN);
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
	calc_create(screen); /* drawn over the sphere when shown */
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
	conn_create(screen); /* over the calculator too */
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_BUDDY)
	epd_buddy_create(screen); /* last: the eyes are drawn over everything */
#endif

	/* the pictures first (the sizes are needed to place them), then the places */
	epd_widget_output_init();
	epd_widget_profile_init();
	epd_widget_battery_init();
	epd_widget_layer_init();
#if IS_ENABLED(CONFIG_KORZ_MEDIA_VOLUME)
	epd_widget_volume_init();
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_SIDES)
	sides_apply(sides_connected());
	k_work_reschedule_for_queue(zmk_display_work_q(), &sides_poll_work,
				    K_MSEC(EPD_SIDES_POLL_MS));
#else
	lv_image_set_src(half_l_obj, &EPD_ICON_HALF_L_OFF_IMG);
	lv_image_set_src(half_r_obj, &EPD_ICON_HALF_R_OFF_IMG);
#endif

	lv_obj_set_pos(output_obj, EPD_OUTPUT_X, EPD_OUTPUT_Y);
	lv_obj_set_pos(profile_obj, EPD_PROFILE_X, EPD_PROFILE_Y);
	lv_obj_set_pos(battery_obj, EPD_BATTERY_X, EPD_BATTERY_Y);
	lv_obj_set_pos(layer_obj, EPD_SPHERE_X, EPD_SPHERE_Y);
	lv_obj_set_pos(arc_obj, EPD_ARC_X, EPD_ARC_Y);
	lv_obj_set_pos(half_l_obj, EPD_HALF_L_X, EPD_HALF_L_Y);
	lv_obj_set_pos(half_r_obj, EPD_HALF_R_X, EPD_HALF_R_Y);
#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
	lv_obj_set_pos(cal_obj, EPD_CAL_X, EPD_CAL_Y);
#endif

#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
	epd_widget_calc_init();
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALIPER)
	epd_widget_cal_init();
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
	epd_widget_conn_init();
#endif
	return screen;
}
