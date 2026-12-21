/* korz-epaper: every setting of the module with its default (the fast driver, the refresh policy, the halves check). config/epd_tune_config.h (if it
 * exists) is read first, so a value written there wins; this file only fills in what is missing.
 * Shared by the driver and the &epdt behavior, so each default lives once. */
#pragma once

#if defined(__has_include)
#if __has_include("epd_tune_config.h")
#include "epd_tune_config.h"
#endif
#endif

/* 0 = the live tuning (&epdt) is not built in: the driver runs on the defaults below, always */
#ifndef EPD_TUNE_ENABLE
#define EPD_TUNE_ENABLE 1
#endif

/* the values the driver starts with, and what &epdt ... EPDT_DEFAULT returns to */
#ifndef EPD_TUNE_BLACK_DEFAULT
#define EPD_TUNE_BLACK_DEFAULT 8
#endif
#ifndef EPD_TUNE_WHITE_DEFAULT
#define EPD_TUNE_WHITE_DEFAULT 8
#endif
#ifndef EPD_TUNE_POLISH_DEFAULT
#define EPD_TUNE_POLISH_DEFAULT 6
#endif
#ifndef EPD_TUNE_DELAY_DEFAULT
#define EPD_TUNE_DELAY_DEFAULT 400
#endif
#ifndef EPD_TUNE_FRAME_DEFAULT
#define EPD_TUNE_FRAME_DEFAULT 2
#endif
#ifndef EPD_TUNE_BORDER_DEFAULT
#define EPD_TUNE_BORDER_DEFAULT 0x80
#endif
#ifndef EPD_TUNE_FLASH_DEFAULT
#define EPD_TUNE_FLASH_DEFAULT 60
#endif

#ifndef EPD_TUNE_SWEEP_DEFAULT
#define EPD_TUNE_SWEEP_DEFAULT 8
#endif
#ifndef EPD_TUNE_WHITEN_DEFAULT
#define EPD_TUNE_WHITEN_DEFAULT 0
#endif
#ifndef EPD_TUNE_CLEAN_DEFAULT
#define EPD_TUNE_CLEAN_DEFAULT 10
#endif
#ifndef EPD_TUNE_FMODE_DEFAULT
#define EPD_TUNE_FMODE_DEFAULT 1
#endif

#if EPD_TUNE_BLACK_DEFAULT < 1 || EPD_TUNE_BLACK_DEFAULT > 60 || EPD_TUNE_WHITE_DEFAULT < 1 || \
	EPD_TUNE_WHITE_DEFAULT > 60
#error "epd_tune_config.h: EPD_TUNE_BLACK_DEFAULT / WHITE_DEFAULT must be 1..60"
#endif
#if EPD_TUNE_POLISH_DEFAULT < 0 || EPD_TUNE_POLISH_DEFAULT > 40
#error "epd_tune_config.h: EPD_TUNE_POLISH_DEFAULT must be 0..40"
#endif
#if EPD_TUNE_DELAY_DEFAULT < 50 || EPD_TUNE_DELAY_DEFAULT > 10000
#error "epd_tune_config.h: EPD_TUNE_DELAY_DEFAULT must be 50..10000"
#endif
#if EPD_TUNE_FRAME_DEFAULT < 0 || EPD_TUNE_FRAME_DEFAULT > 7
#error "epd_tune_config.h: EPD_TUNE_FRAME_DEFAULT must be 0..7"
#endif
#if EPD_TUNE_BORDER_DEFAULT < 0 || EPD_TUNE_BORDER_DEFAULT > 0xFF
#error "epd_tune_config.h: EPD_TUNE_BORDER_DEFAULT must be 0..0xFF"
#endif
#if EPD_TUNE_SWEEP_DEFAULT < 0 || EPD_TUNE_SWEEP_DEFAULT > 1000
#error "epd_tune_config.h: EPD_TUNE_SWEEP_DEFAULT must be 0..1000"
#endif
#if EPD_TUNE_WHITEN_DEFAULT < 0 || EPD_TUNE_WHITEN_DEFAULT > 40
#error "epd_tune_config.h: EPD_TUNE_WHITEN_DEFAULT must be 0..40"
#endif
#if EPD_TUNE_CLEAN_DEFAULT < 1 || EPD_TUNE_CLEAN_DEFAULT > 60
#error "epd_tune_config.h: EPD_TUNE_CLEAN_DEFAULT must be 1..60"
#endif
#if EPD_TUNE_FMODE_DEFAULT < 0 || EPD_TUNE_FMODE_DEFAULT > 1
#error "epd_tune_config.h: EPD_TUNE_FMODE_DEFAULT must be 0 or 1"
#endif
#if EPD_TUNE_FLASH_DEFAULT < 0 || EPD_TUNE_FLASH_DEFAULT > 100000
#error "epd_tune_config.h: EPD_TUNE_FLASH_DEFAULT must be 0..100000"
#endif

/* clean-up policy of the partial-update display (CONFIG_KORZ_EPD_REFRESH) */
#ifndef EPD_FULL_IDLE_S
#define EPD_FULL_IDLE_S 20 /* clean up this many seconds after the last change */
#endif
#ifndef EPD_FULL_AFTER_CHANGES
#define EPD_FULL_AFTER_CHANGES 12 /* ... or after this many changes in a row (0 = only when idle) */
#endif
#if EPD_FULL_IDLE_S < 1 || EPD_FULL_IDLE_S > 3600
#error "epd_tune_config.h: EPD_FULL_IDLE_S must be 1..3600"
#endif
#if EPD_FULL_AFTER_CHANGES < 0 || EPD_FULL_AFTER_CHANGES > 1000
#error "epd_tune_config.h: EPD_FULL_AFTER_CHANGES must be 0..1000"
#endif

/* how often the status screen checks which keyboard halves are connected, ms (CONFIG_KORZ_EPD_SIDES) */
#ifndef EPD_ICON_CAL_BLINK_MS
#define EPD_ICON_CAL_BLINK_MS 0
#endif
#if EPD_ICON_CAL_BLINK_MS != 0 && (EPD_ICON_CAL_BLINK_MS < 500 || EPD_ICON_CAL_BLINK_MS > 10000)
#error "epd_tune_config.h: EPD_ICON_CAL_BLINK_MS must be 0 (no blink) or 500..10000"
#endif
#ifndef EPD_SIDES_POLL_MS
#define EPD_SIDES_POLL_MS 500
#endif
#if EPD_SIDES_POLL_MS < 100 || EPD_SIDES_POLL_MS > 5000
#error "epd_tune_config.h: EPD_SIDES_POLL_MS must be 100..5000"
#endif
