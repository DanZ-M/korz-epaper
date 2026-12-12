/*
 * korz-epaper: where everything goes on the 200 x 200 panel. Pixels from the top-left corner.
 * Change a number here and rebuild; nothing else needs to move.
 */
#pragma once
#include "epd_icons.h"

/* top row */
#define EPD_OUTPUT_X 8
#define EPD_OUTPUT_Y 8
#define EPD_PROFILE_X 56
#define EPD_PROFILE_Y 14
#define EPD_BATTERY_MARGIN_X 8 /* from the right edge */
#define EPD_BATTERY_Y 8

/* the layer sphere: its centre; the volume arc is drawn around it */
#define EPD_SPHERE_CX 100
#define EPD_SPHERE_CY 104

/* the two halves of the keyboard, along the bottom corners */
#define EPD_HALF_MARGIN_X 6
#define EPD_HALF_Y 157

/* the caliper status, centred between the two halves (44 px wide, never wider than a half) */
#define EPD_CAL_Y EPD_HALF_Y

/* calculator (korz-calc): the whole screen while calculator mode is on. A 16 px status bar,
 * EPD_CALC_ROWS calculations of EPD_CALC_ROW_H px (16 px expression + 21 px result), a rule, and the
 * line being edited (24 px bold). Change the number of rows only together with the heights here. */
#define EPD_CALC_X 0
#define EPD_CALC_Y 0
#define EPD_CALC_W 200
#define EPD_CALC_H 200
#define EPD_CALC_ROWS 4
#define EPD_CALC_ROW_H 37
#define EPD_CALC_HIST_Y 18                       /* 18 + 4 * 37 = 166 */
#define EPD_CALC_LINE_Y 173                      /* the edit line, 24 px high, ends at 197 */
