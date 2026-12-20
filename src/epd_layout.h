/*
 * korz-epaper: where everything goes on the 200 x 200 panel. Pixels from the top-left corner.
 * Change a number here and rebuild; nothing else needs to move.
 */
#pragma once
#include "epd_icons.h"

/* Where each picture goes: the pixel of its UPPER LEFT corner, counted from the top-left corner of the panel.
 * The numbers below are for the built-in icons. To move one, set the same name in config/epd_icons_config.h
 * (EPD_OUTPUT_X, EPD_OUTPUT_Y, ...), which is read first. */

/* top row */
#ifndef EPD_OUTPUT_X
#define EPD_OUTPUT_X 8
#endif
#ifndef EPD_OUTPUT_Y
#define EPD_OUTPUT_Y 8
#endif
#ifndef EPD_PROFILE_X
#define EPD_PROFILE_X 56
#endif
#ifndef EPD_PROFILE_Y
#define EPD_PROFILE_Y 14
#endif
#ifndef EPD_BATTERY_MARGIN_X
#define EPD_BATTERY_MARGIN_X 8 /* default only: gap from the right edge to the 20 px wide battery */
#endif
#ifndef EPD_BATTERY_X
#define EPD_BATTERY_X (200 - EPD_BATTERY_MARGIN_X - 20)
#endif
#ifndef EPD_BATTERY_Y
#define EPD_BATTERY_Y 8
#endif

/* the temperature text, under the output icon (36 x 38 px, ends at y = 46) */
#ifndef EPD_TEMP_X
#define EPD_TEMP_X EPD_OUTPUT_X
#endif
#ifndef EPD_TEMP_Y
#define EPD_TEMP_Y (EPD_OUTPUT_Y + 40)
#endif

/* the layer sphere: its centre (the default for the corners below; the volume arc is drawn around it) */
#ifndef EPD_SPHERE_CX
#define EPD_SPHERE_CX 100
#endif
#ifndef EPD_SPHERE_CY
#define EPD_SPHERE_CY 104
#endif
#ifndef EPD_SPHERE_X
#define EPD_SPHERE_X (EPD_SPHERE_CX - EPD_SPHERE_W / 2)
#endif
#ifndef EPD_SPHERE_Y
#define EPD_SPHERE_Y (EPD_SPHERE_CY - EPD_SPHERE_H / 2)
#endif
#ifndef EPD_ARC_X
#define EPD_ARC_X (EPD_SPHERE_CX - EPD_ARC_CX)
#endif
#ifndef EPD_ARC_Y
#define EPD_ARC_Y (EPD_SPHERE_CY - EPD_ARC_CY)
#endif

/* the two halves of the keyboard, along the bottom corners (48 x 37 px each) */
#ifndef EPD_HALF_MARGIN_X
#define EPD_HALF_MARGIN_X 6 /* default only */
#endif
#ifndef EPD_HALF_Y
#define EPD_HALF_Y 157 /* default only */
#endif
#ifndef EPD_HALF_L_X
#define EPD_HALF_L_X EPD_HALF_MARGIN_X
#endif
#ifndef EPD_HALF_L_Y
#define EPD_HALF_L_Y EPD_HALF_Y
#endif
#ifndef EPD_HALF_R_X
#define EPD_HALF_R_X (200 - EPD_HALF_MARGIN_X - 48)
#endif
#ifndef EPD_HALF_R_Y
#define EPD_HALF_R_Y EPD_HALF_Y
#endif

/* the caliper status, centred between the two halves (44 x 37 px, never wider than a half) */
#ifndef EPD_CAL_X
#define EPD_CAL_X ((200 - 44) / 2)
#endif
#ifndef EPD_CAL_Y
#define EPD_CAL_Y EPD_HALF_Y
#endif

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
