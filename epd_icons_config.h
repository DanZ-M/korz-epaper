/* ===========================================================================
 * epd_icons_config.h - your own icons, where every picture goes, and the temperature text.
 * Copy it to your ZMK config folder (config/epd_icons_config.h, next to buddy_config.h).
 * Without the file, or with everything below left as it is, the built-in icons and places are used.
 * Switch the temperature text off with CONFIG_KORZ_EPD_TEMP=n in korzdongle.conf.
 *
 * 1. THE SWITCH
 *      EPD_ICONS_CUSTOM 0   the built-in icons for everything (the per-icon switches below are ignored)
 *      EPD_ICONS_CUSTOM 1   the icons whose own switch is 1 come from your bytes; the rest stay built-in
 *
 * 2. THE LIST OF ICONS (name, built-in size, where it shows, what it means)
 *      BAT_CHARGING                          20x38 (3 bytes/row) battery   charging (usb power present)
 *      BAT_99 BAT_93 BAT_87 BAT_80 BAT_73    20x38 (3 bytes/row) battery   charge level: the icon of the first number that
 *      BAT_67 BAT_60 BAT_53 BAT_47 BAT_40                      is <= the charge in percent
 *      BAT_33 BAT_27 BAT_20 BAT_13 BAT_7
 *      BAT_2
 *      OUT_USB OUT_BLE_ADV                   36x38 (5 bytes/row) output    usb / bluetooth advertising /
 *      OUT_BLE_CONN OUT_BLE_DISC                               connected / disconnected
 *      PROF_USB PROF_UNKNOWN                 74x26 (10 bytes/row) profile   usb, or a profile that is not known
 *      PROF_1 PROF_2 PROF_3 PROF_4 PROF_5    74x26 (10 bytes/row) profile   bluetooth profile 1..5
 *      SPHERE_0 SPHERE_1 SPHERE_2 SPHERE_3   94x72 (12 bytes/row) sphere    layer 0..3
 *      SPHERE_UNKNOWN                        94x72 (12 bytes/row) sphere    any other layer
 *      ARC_0 ... ARC_7                       128x78 (16 bytes/row) arc       volume, 0..7 segments (white is see-through)
 *      ARC_MUTED                             128x78 (16 bytes/row) arc       muted
 *      HALF_L_ON HALF_L_OFF                  48x37 (6 bytes/row) halves    left half connected / not
 *      HALF_R_ON HALF_R_OFF                  48x37 (6 bytes/row) halves    right half connected / not
 *      CAL_SEARCH CAL_READY CAL_CALC         44x37 (6 bytes/row) caliper   searching / ready / readings go to the calculator
 *
 * 3. YOUR OWN ICON, step by step
 *    a. Draw it in a pixel editor, black on white, any size up to 200x200.
 *    b. Open https://javl.github.io/image2cpp/ and load the picture. Settings:
 *         Canvas size ......... the real size of your picture (width x height in pixels)
 *         Background color .... white        Invert image colors .... off
 *         Brightness threshold  128          Scaling ................ original size
 *         Code output format .. Arduino code
 *         Draw mode ........... Horizontal - 1 bit per pixel
 *       Press "Generate code".
 *    c. In the code box, copy only the bytes: everything between the { and the }, not the line with the name.
 *    d. Make the file config/widgets/<name>.inc (the name of the icon in small letters, from the list above,
 *       e.g. config/widgets/cal_ready.inc) and paste the bytes into it exactly as image2cpp wrote them: no
 *       backslashes, no { }, nothing else. A file that exists switches its icon on by itself.
 *       Then write the picture's width and height in this file (only if they differ from the built-in size):
 *           #define EPD_ICON_CAL_READY_W 44
 *           #define EPD_ICON_CAL_READY_H 37
 *       To go back to the built-in picture without deleting the file: #define EPD_ICON_CAL_READY_CUSTOM 0
 *       (The older way still works: EPD_ICON_<NAME>_DATA here, every line ending in a backslash. Use one way
 *       per icon, not both.)
 *    e. Set EPD_ICONS_CUSTOM 1 above. If the number of bytes does not fit width x height the build stops
 *       with "the pasted icon bytes do not fit W x H": a row is (W+7)/8 bytes, so the total is that times H.
 *    f. White-on-black art: set the icon's _INVERT to 1. If the picture on the screen is the negative of what
 *       you drew, change _INVERT.
 *    To check an icon before you build:  python3 tools/icon_preview.py config/epd_icons_config.h
 *    (prints every custom icon as text, and --screen screen.png draws the whole screen with your icons).
 *
 * 4. WHERE EACH PICTURE GOES
 *    The corner of each picture, in pixels from the top-left corner of the panel (0..199). Set only what you
 *    want to move; the numbers in brackets are the built-in places. The icons of one group share the place:
 *    a bigger custom icon grows to the right and down from its corner.
 *      EPD_OUTPUT_X, EPD_OUTPUT_Y       output icon        (8, 8)
 *      EPD_PROFILE_X, EPD_PROFILE_Y     profile icon       (56, 14)
 *      EPD_BATTERY_X, EPD_BATTERY_Y     battery            (172, 8)
 *      EPD_SPHERE_X, EPD_SPHERE_Y       layer sphere       (53, 68)
 *      EPD_ARC_X, EPD_ARC_Y             volume arc         (42, 48)
 *      EPD_HALF_L_X, EPD_HALF_L_Y       left half          (6, 157)
 *      EPD_HALF_R_X, EPD_HALF_R_Y       right half         (146, 157)
 *      EPD_CAL_X, EPD_CAL_Y             caliper            (78, 157)
 *      EPD_TEMP_X, EPD_TEMP_Y           temperature text   (8, 48), 56 px wide, 16 px high
 *
 * 5. THE TEMPERATURE TEXT (chip temperature of the motion sensor, a few degrees above the room)
 * =========================================================================== */

/* ---- 1. the switch ---- */
#define EPD_ICONS_CUSTOM 0

/* ---- your icons: the bytes are in config/widgets/<name>.inc; size and invert go here ---- */
/*
#define EPD_ICON_CAL_READY_W 44
#define EPD_ICON_CAL_READY_H 37
#define EPD_ICON_CAL_READY_INVERT 0
#define EPD_ICON_CAL_READY_CUSTOM 1
*/

/* ---- 4. places (uncomment to move) ---- */
/* #define EPD_CAL_X 78 */
/* #define EPD_CAL_Y 157 */

/* ---- 5. temperature ---- */
#define EPD_TEMP_SAMPLE_S  5     /* read the sensor every this many seconds                              */
#define EPD_TEMP_AVERAGE   12    /* show the average of this many readings (12 x 5 s = one minute)       */
#define EPD_TEMP_STEP_MC   200   /* redraw only when the average moved this much (milli-degrees: 200 = 0.2 C) */
#define EPD_TEMP_OFFSET_MC 0     /* added to the reading, to match a thermometer (milli-degrees, may be negative) */
