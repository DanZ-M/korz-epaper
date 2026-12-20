/* korz-epaper: the temperature text under the output icon. The chip temperature comes from korz-imu
 * (the one sensor reader); it is averaged and the text is redrawn only when it really moved, so the
 * e-paper is not refreshed for sensor noise. Settings: config/epd_icons_config.h (EPD_TEMP_*). */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zmk/display.h>
#include <korz/imu.h>

#include "epd_layout.h"
#include "epd_refresh.h"
#include "epd_temp.h"
#include "epd_temp_core.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

LV_FONT_DECLARE(epd_font_temp); /* 8 x 16 pixel font (GNU Unifont): digits, - + . space C F and the degree sign */

#define TEMP_W 56 /* 7 characters of 8 px */

static lv_obj_t *temp_obj;
static struct k_work_delayable temp_work;
static struct epd_temp temp_state;

static void temp_tick(struct k_work *work)
{
	int32_t mc;
	char text[12];

	(void)work;
	if (korz_imu_get_temp(&mc) == 0 &&
	    epd_temp_feed(&temp_state, mc, EPD_TEMP_AVERAGE, EPD_TEMP_STEP_MC, EPD_TEMP_OFFSET_MC, text,
			  sizeof(text))) {
		epd_refresh_touch(temp_obj);
		lv_label_set_text(temp_obj, text);
		epd_refresh_touch(temp_obj);
		epd_refresh_note();
		LOG_DBG("temperature text %s", text);
	}
	k_work_reschedule_for_queue(zmk_display_work_q(), &temp_work, K_SECONDS(EPD_TEMP_SAMPLE_S));
}

void epd_temp_create(lv_obj_t *screen)
{
	temp_obj = lv_label_create(screen);
	lv_label_set_long_mode(temp_obj, LV_LABEL_LONG_MODE_CLIP);
	lv_label_set_text(temp_obj, "");
	lv_obj_set_style_text_font(temp_obj, &epd_font_temp, LV_PART_MAIN);
	lv_obj_set_style_text_color(temp_obj, lv_color_black(), LV_PART_MAIN);
	lv_obj_set_style_text_align(temp_obj, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
	lv_obj_set_width(temp_obj, TEMP_W);
	lv_obj_set_pos(temp_obj, EPD_TEMP_X, EPD_TEMP_Y);

	k_work_init_delayable(&temp_work, temp_tick);
	/* the sensor needs a moment after power-up; the first text appears with the first reading */
	k_work_reschedule_for_queue(zmk_display_work_q(), &temp_work, K_SECONDS(2));
}
