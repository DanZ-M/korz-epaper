/* korz-epaper: the temperature text under the output icon (CONFIG_KORZ_EPD_TEMP) */
#pragma once
#include <lvgl.h>

/* make the label on the status screen and start reading the sensor; call from the display work queue */
void epd_temp_create(lv_obj_t *screen);
