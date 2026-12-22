/*
 * korz-epaper desk buddy: eyes on the e-paper. The state machine is buddy_core.c (tested on the
 * computer); this file draws it with LVGL shapes (no bitmaps) and feeds it key, layer, calculator
 * and movement events. Everything LVGL runs on the display work queue.
 */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <dt-bindings/korz/buddy.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <korz/buddy.h>

#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
#include <korz/calc.h>
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
#include <korz/conn.h>
#endif
#if IS_ENABLED(CONFIG_KORZ_IMU)
#include <korz/imu.h> /* the dongle moved: wake the eyes (the display flip follows in a later build) */
#endif

#include "buddy_core.h"
#include "buddy_defaults.h"

LV_FONT_DECLARE(epd_font_calc_mid);

static struct buddy bud;
static K_MUTEX_DEFINE(bud_lock);
static struct k_work_delayable tick_work;

static lv_obj_t *cover, *eye[2], *lid[2], *smile[2], *zlabel;
static enum buddy_screen shown = BS_NORMAL;
static struct buddy_pose applied;
static bool have_applied;
static uint32_t last_draw;

static void schedule(uint32_t ms)
{
	k_work_reschedule_for_queue(zmk_display_work_q(), &tick_work, K_MSEC(ms));
}

static void show(lv_obj_t *o, bool on)
{
	if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == on) {
		if (on) {
			lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
		} else {
			lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
		}
	}
}

#define SHADE(v) ((BUDDY_INVERT) ? 255 - (v) : (v))
#define EYE_COLOR lv_color_make(SHADE(BUDDY_EYE_SHADE), SHADE(BUDDY_EYE_SHADE), SHADE(BUDDY_EYE_SHADE))
#define BG_COLOR lv_color_make(SHADE(BUDDY_BG_SHADE), SHADE(BUDDY_BG_SHADE), SHADE(BUDDY_BG_SHADE))

static lv_obj_t *shape(lv_obj_t *screen, bool white)
{
	lv_obj_t *o = lv_obj_create(screen);

	lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_style_bg_color(o, white ? EYE_COLOR : BG_COLOR, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_width(o, 0, LV_PART_MAIN);
	lv_obj_set_style_pad_all(o, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(o, 0, LV_PART_MAIN);
	lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
	return o;
}

static void draw_eyes(const struct buddy_pose *p)
{
	int16_t r = BUDDY_EYE_RADIUS < p->h / 2 ? BUDDY_EYE_RADIUS : p->h / 2;
	int16_t pitch = BUDDY_EYE_W / 2 + BUDDY_EYE_GAP / 2; /* centre of an eye from the middle */

	for (int i = 0; i < 2; i++) {
		int16_t cx = 100 + (i == 0 ? -pitch : pitch) + p->dx;
		int16_t cy = BUDDY_EYE_CENTER_Y + p->dy;
		int16_t x = cx - p->w / 2, y = cy - p->h / 2;

		lv_obj_set_size(eye[i], p->w, p->h);
		lv_obj_set_pos(eye[i], x, y);
		lv_obj_set_style_radius(eye[i], r, LV_PART_MAIN);
		show(eye[i], true);

		/* a lid: screen colour over the top of the eye */
		if (p->lid_top > 0) {
			lv_obj_set_size(lid[i], p->w + 8, p->lid_top + 4);
			lv_obj_set_pos(lid[i], x - 4, y - 4);
		}
		show(lid[i], p->lid_top > 0);

		/* happy: a screen-coloured arch eats the bottom of the eye, leaving ^ */
		if (p->happy) {
			lv_obj_set_size(smile[i], p->w + 24, p->h * 8 / 10);
			lv_obj_set_pos(smile[i], x - 12, y + p->h / 2);
			lv_obj_set_style_radius(smile[i], LV_RADIUS_CIRCLE, LV_PART_MAIN);
		}
		show(smile[i], p->happy);
	}
	show(zlabel, p->z);
	if (p->z) {
		lv_obj_set_pos(zlabel, 100 + pitch + p->w / 2 - 10, BUDDY_EYE_CENTER_Y - 70);
	}
}

static void draw(enum buddy_screen scr, const struct buddy_pose *p)
{
	show(cover, scr != BS_NORMAL);
	if (scr == BS_EYES) {
		draw_eyes(p);
	} else {
		for (int i = 0; i < 2; i++) {
			show(eye[i], false);
			show(lid[i], false);
			show(smile[i], false);
		}
		show(zlabel, false);
	}
}

static bool pose_same(const struct buddy_pose *a, const struct buddy_pose *b)
{
	return a->w == b->w && a->h == b->h && a->dx == b->dx && a->dy == b->dy &&
	       a->lid_top == b->lid_top && a->happy == b->happy && a->z == b->z;
}

static void tick_fn(struct k_work *work)
{
	uint32_t now = k_uptime_get_32(), next;
	enum buddy_screen scr;
	struct buddy_pose pose;

	k_mutex_lock(&bud_lock, K_FOREVER);
	buddy_tick(&bud, now);
	scr = buddy_screen(&bud);
	pose = bud.pose;
	next = buddy_next_ms(&bud, now);
	k_mutex_unlock(&bud_lock);

	bool screen_changed = scr != shown;
	bool pose_changed = scr == BS_EYES && (!have_applied || !pose_same(&pose, &applied));

	if (screen_changed || pose_changed) {
		/* a new picture within the minimum frame time waits: e-paper is not a video screen */
		if (!screen_changed && now - last_draw < BUDDY_MIN_FRAME_MS) {
			next = BUDDY_MIN_FRAME_MS - (now - last_draw);
		} else {
			draw(scr, &pose);
			shown = scr;
			applied = pose;
			have_applied = scr == BS_EYES;
			last_draw = now;
		}
	}
	if (next != 0xFFFFFFFFU) {
		schedule(next < 50 ? 50 : next);
	}
}

/* ---- inputs ---- */

static int buddy_listener(const zmk_event_t *eh)
{
	uint32_t now = k_uptime_get_32();
	const struct zmk_position_state_changed *pos = as_zmk_position_state_changed(eh);
	const struct zmk_keycode_state_changed *kc = as_zmk_keycode_state_changed(eh);
	const struct zmk_layer_state_changed *ly = as_zmk_layer_state_changed(eh);
#if IS_ENABLED(CONFIG_KORZ_IMU)
	const struct korz_imu_changed *im = as_korz_imu_changed(eh);
#endif

	k_mutex_lock(&bud_lock, K_FOREVER);
	if (pos != NULL) {
		if (pos->state) {
			buddy_key(&bud, now, false);
		}
	} else if (kc != NULL) {
		if (kc->state && BUDDY_INTERRUPT_KEY != 0 && kc->usage_page == HID_USAGE_KEY &&
		    kc->keycode == BUDDY_INTERRUPT_KEY) {
			buddy_key(&bud, now, true);
		}
	} else if (ly != NULL) {
		if (ly->state && BUDDY_INTERRUPT_LAYER >= 0 && ly->layer == BUDDY_INTERRUPT_LAYER) {
			buddy_interrupt(&bud, now);
		}
	}
#if IS_ENABLED(CONFIG_KORZ_IMU)
	else if (im != NULL) {
		if (im->type == KORZ_IMU_MOTION) {
			buddy_motion(&bud, now);
		}
	}
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC) || IS_ENABLED(CONFIG_KORZ_EPD_CONN)
	else {
		bool block = false; /* a full-screen window is on: calculator, connections */
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
		struct korz_calc_view v;

		korz_calc_get_view(&v);
		block |= v.active;
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
		block |= korz_conn_is_open();
#endif
		buddy_block(&bud, now, block);
	}
#endif
	k_mutex_unlock(&bud_lock);
	schedule(0);
	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(epd_buddy, buddy_listener);
ZMK_SUBSCRIPTION(epd_buddy, zmk_position_state_changed);
ZMK_SUBSCRIPTION(epd_buddy, zmk_keycode_state_changed);
ZMK_SUBSCRIPTION(epd_buddy, zmk_layer_state_changed);
#if IS_ENABLED(CONFIG_KORZ_EPD_CALC)
ZMK_SUBSCRIPTION(epd_buddy, korz_calc_changed);
#endif
#if IS_ENABLED(CONFIG_KORZ_EPD_CONN)
ZMK_SUBSCRIPTION(epd_buddy, korz_conn_changed);
#endif
#if IS_ENABLED(CONFIG_KORZ_IMU)
ZMK_SUBSCRIPTION(epd_buddy, korz_imu_changed);
#endif

void korz_buddy_motion(void)
{
	k_mutex_lock(&bud_lock, K_FOREVER);
	buddy_motion(&bud, k_uptime_get_32());
	k_mutex_unlock(&bud_lock);
	schedule(0);
}

void korz_buddy_command(int cmd)
{
	uint32_t now = k_uptime_get_32();

	k_mutex_lock(&bud_lock, K_FOREVER);
	switch (cmd) {
	case BUDDY_MOOD: buddy_mood(&bud, now); break;
	case BUDDY_OFF: buddy_enable(&bud, now, 0); break;
	case BUDDY_ON: buddy_enable(&bud, now, 1); break;
	case BUDDY_TOGGLE: buddy_enable(&bud, now, 2); break;
	default: break;
	}
	k_mutex_unlock(&bud_lock);
	schedule(0);
}

/* the objects are the last of the screen: drawn over everything when shown */
void epd_buddy_create(lv_obj_t *screen)
{
	cover = shape(screen, false);
	lv_obj_set_pos(cover, 0, 0);
	lv_obj_set_size(cover, 200, 200);
	for (int i = 0; i < 2; i++) {
		eye[i] = shape(screen, true);
		lid[i] = shape(screen, false);
		smile[i] = shape(screen, false);
	}
	zlabel = lv_label_create(screen);
	lv_label_set_text(zlabel, "zZ");
	lv_obj_set_style_text_font(zlabel, &epd_font_calc_mid, LV_PART_MAIN);
	lv_obj_set_style_text_color(zlabel, EYE_COLOR, LV_PART_MAIN);
	lv_obj_add_flag(zlabel, LV_OBJ_FLAG_HIDDEN);

	k_mutex_lock(&bud_lock, K_FOREVER);
	buddy_init(&bud, k_uptime_get_32(), k_uptime_get_32() ^ 0xA5C3E1U);
	k_mutex_unlock(&bud_lock);
	k_work_init_delayable(&tick_work, tick_fn);
	schedule(1000);
}
