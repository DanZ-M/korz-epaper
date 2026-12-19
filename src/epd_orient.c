/*
 * korz-epaper: the picture follows the dongle. When korz-imu reports a new orientation (the dongle was
 * turned and then held still) the whole screen is drawn again, turned the other way, in one update.
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <korz/imu.h>
#include <korz/epd_orient.h>

static struct k_work turn_work;
static atomic_t wanted = ATOMIC_INIT(0);
static int applied; /* degrees now on the screen */

static void turn_fn(struct k_work *work)
{
	const struct device *disp = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	int deg = (int)atomic_get(&wanted);

	if (deg == applied || !device_is_ready(disp)) {
		return;
	}
	/* hold the flushes, draw everything again, then one update for the whole screen */
	display_blanking_on(disp);
	if (korz_epd_set_rotation(deg) == 0) {
		applied = deg;
		lv_obj_invalidate(lv_screen_active());
		lv_refr_now(NULL);
	}
	display_blanking_off(disp);
	LOG_INF("epd orientation %d", applied);
}

static int orient_listener(const zmk_event_t *eh)
{
	const struct korz_imu_changed *ev = as_korz_imu_changed(eh);

	if (ev != NULL && ev->type == KORZ_IMU_ORIENT) {
		atomic_set(&wanted, ev->orientation);
		k_work_submit_to_queue(zmk_display_work_q(), &turn_work);
	}
	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(epd_orient, orient_listener);
ZMK_SUBSCRIPTION(epd_orient, korz_imu_changed);

static int epd_orient_init(void)
{
	k_work_init(&turn_work, turn_fn);
	return 0;
}

SYS_INIT(epd_orient_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
