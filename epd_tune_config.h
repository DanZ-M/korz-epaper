/* ===========================================================================
 * epd_tune_config.h - limits and steps for tuning the fast e-paper driver from the keyboard.
 * Copy it to your ZMK config folder (config/epd_tune_config.h, next to keyfx_config.h).
 * Without it the module uses the values written here.
 *
 * HOW IT WORKS
 *   &epdt EPDT_BLACK EPDT_UP   (and EPDT_DOWN) changes one setting by one step, within MIN..MAX.
 *   &epdt EPDT_BLACK EPDT_DEFAULT   puts that one back, &epdt EPDT_ALL EPDT_DEFAULT all of them.
 *   &epdt EPDT_ALL EPDT_TYPE   types the settings into the computer, e.g.
 *                              "b8 w8 p6 d400 f2 r128 n60 s4000": copy them to Kconfig when happy.
 *   &epdt EPDT_ALL EPDT_TEST   inverts the whole screen and back, using the current settings,
 *                              so you can judge contrast, speed and ghosting.
 *   The values live in RAM only: a reset or power-off brings back the boot values, which are the
 *   Kconfig values (CONFIG_KORZ_EPD_FAST_*) and, for the SPI clock, the overlay's
 *   mipi-max-frequency. The limits below are the only safety net: nothing is checked against
 *   what the panel can take.
 *
 * WHAT EACH SETTING DOES, AND WHAT GOES WRONG AT THE EXTREMES
 *   BLACK / WHITE pulses  How many times a changed pixel is driven toward black / white, one
 *     20 ms scan each. More = deeper colour, fewer faint ghosts, but a slower update (about
 *     20 ms x pulses) and more charge pushed into the ink. Too many: a "burnt" look, image
 *     retention that stays after the next update, shorter panel life. Too few: grey, washed-out
 *     pixels and ghost images of the previous screen.
 *   POLISH pulses  Extra passes over the changed area when the screen is quiet. They sharpen the
 *     result without slowing the first update. 0 = none. Same risks as above; every pass is also
 *     a visible flicker of that area while it runs.
 *   DELAY  Quiet time before the polish starts (ms). Short = the polish interrupts fast typing
 *     more often; long = the grey look stays longer.
 *   FRAME  The waveform's frame rate code 0..7. Higher = shorter frames, so each pulse is
 *     shorter: faster updates but each pulse moves the ink less (contrast drops, so you need
 *     more pulses). Low = long pulses: strong, slow. Too high a rate and the pulses may not
 *     move the ink at all.
 *   BORDER  Value of the border waveform register (0x3C). Decides what the 1 px frame around the
 *     picture does during fast updates: 0x80 holds it still, others make it flash with the
 *     picture. Wrong values show as a dark or flickering edge; harmless but ugly.
 *   FLASH  A full flashing refresh (the factory waveform, about 2 s) after this many fast
 *     updates; it cleans the accumulated ghosting. 0 = never. Long intervals: ghosts build up,
 *     and a panel never given a factory refresh slowly drifts to grey.
 *   SPI  Clock of the display link, kHz. Faster = shorter transfers (matters for large updates).
 *     The controller is specified to 20 MHz for writes; beyond that, or with long wires, you get
 *     corrupted pictures or no response at all (the next update then repeats as a full refresh).
 * =========================================================================== */

/* each setting: MIN, MAX, STEP (all in the unit of the setting) */
#define EPD_TUNE_BLACK_MIN    1
#define EPD_TUNE_BLACK_MAX    60
#define EPD_TUNE_BLACK_STEP   1

#define EPD_TUNE_WHITE_MIN    1
#define EPD_TUNE_WHITE_MAX    60
#define EPD_TUNE_WHITE_STEP   1

#define EPD_TUNE_POLISH_MIN   0
#define EPD_TUNE_POLISH_MAX   40
#define EPD_TUNE_POLISH_STEP  1

#define EPD_TUNE_DELAY_MIN    50
#define EPD_TUNE_DELAY_MAX    5000
#define EPD_TUNE_DELAY_STEP   50

#define EPD_TUNE_FRAME_MIN    0
#define EPD_TUNE_FRAME_MAX    7
#define EPD_TUNE_FRAME_STEP   1

#define EPD_TUNE_FLASH_MIN    0
#define EPD_TUNE_FLASH_MAX    1000
#define EPD_TUNE_FLASH_STEP   10

/* the border register steps through this list, from the first value to the last */
#define EPD_TUNE_BORDER_LIST  0x00, 0x01, 0x02, 0x03, 0x05, 0x3C, 0x40, 0x70, 0x80, 0xC0

/* the SPI clock steps through this list (kHz), lowest first */
#define EPD_TUNE_SPI_LIST_KHZ 1000, 2000, 4000, 8000, 10000, 16000, 20000, 24000, 32000
