/* korz-epaper: every setting of the icons and of the temperature text, with its default.
 * config/epd_icons_config.h (if it exists) is read first, so a value written there wins. */
#pragma once

#if defined(__has_include)
#if __has_include("epd_icons_config.h")
#include "epd_icons_config.h"
#endif
#endif

/* 0: the built-in icons for everything. 1: the icons that are switched on one by one in the config file. */
#ifndef EPD_ICONS_CUSTOM
#define EPD_ICONS_CUSTOM 0
#endif
#if EPD_ICONS_CUSTOM != 0 && EPD_ICONS_CUSTOM != 1
#error "epd_icons_config.h: EPD_ICONS_CUSTOM must be 0 or 1"
#endif

#include "epd_icon_slots.h"

/* the temperature text under the output icon (needs korz-imu; CONFIG_KORZ_EPD_TEMP) */
#ifndef EPD_TEMP_SAMPLE_S
#define EPD_TEMP_SAMPLE_S 5 /* read the sensor every this many seconds */
#endif
#ifndef EPD_TEMP_AVERAGE
#define EPD_TEMP_AVERAGE 12 /* ... and show the average of this many readings (12 x 5 s = one minute) */
#endif
#ifndef EPD_TEMP_STEP_MC
#define EPD_TEMP_STEP_MC 200 /* redraw only when the average moved by at least this much, milli-degrees */
#endif
#ifndef EPD_TEMP_OFFSET_MC
#define EPD_TEMP_OFFSET_MC 0 /* added to the chip temperature, to tune it to a thermometer (milli-degrees) */
#endif
#if EPD_TEMP_SAMPLE_S < 1 || EPD_TEMP_SAMPLE_S > 600
#error "epd_icons_config.h: EPD_TEMP_SAMPLE_S must be 1..600"
#endif
#if EPD_TEMP_AVERAGE < 1 || EPD_TEMP_AVERAGE > 120
#error "epd_icons_config.h: EPD_TEMP_AVERAGE must be 1..120"
#endif
#if EPD_TEMP_STEP_MC < 100 || EPD_TEMP_STEP_MC > 5000
#error "epd_icons_config.h: EPD_TEMP_STEP_MC must be 100..5000"
#endif
#if EPD_TEMP_OFFSET_MC < -20000 || EPD_TEMP_OFFSET_MC > 20000
#error "epd_icons_config.h: EPD_TEMP_OFFSET_MC must be -20000..20000"
#endif
