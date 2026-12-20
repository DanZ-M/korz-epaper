/* korz-epaper: every setting of the fast driver with its default. config/epd_tune_config.h (if it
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
