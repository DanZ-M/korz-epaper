/* ===========================================================================
 * epd_tune_config.h - every value of the e-paper module: the fast driver and its live tuning, the clean-up
 * policy and the check of the keyboard halves. (Icons and places: epd_icons_config.h; desk buddy: buddy_config.h.)
 * Copy it to your ZMK config folder (config/epd_tune_config.h, next to keyfx_config.h).
 * Without it the module uses the values written here.
 *
 * LEVELS (the same in every korz module)
 *   korzdongle.conf / korz.conf   only the switch: CONFIG_KORZ_EPD_FAST=y (or n: the module is off
 *                                 and the build still works; &epdt then does nothing).
 *   this file                     every value of the module: the defaults, the live tuning on/off,
 *                                 the limits and steps. Anything left out takes the default
 *                                 written in src/epd_defaults.h.
 *   Kconfig                       only the switch and what it needs; no values.
 * =========================================================================== */

/* ---- the values the driver starts with (and &epdt ... EPDT_DEFAULT returns to) ---- */
#define EPD_TUNE_BLACK_DEFAULT   8     /* drive passes toward black                          */
#define EPD_TUNE_WHITE_DEFAULT   8     /* drive passes toward white                          */
#define EPD_TUNE_POLISH_DEFAULT  6     /* extra passes when the screen is quiet (0 = none)   */
#define EPD_TUNE_DELAY_DEFAULT   400   /* quiet time before the polish and power-off, ms     */
#define EPD_TUNE_FRAME_DEFAULT   2     /* waveform frame rate code 0..7                      */
#define EPD_TUNE_BORDER_DEFAULT  0x80  /* border waveform for fast updates (0x80 = still)    */
#define EPD_TUNE_FLASH_DEFAULT   60    /* full refresh after this many fast updates (0 = never)  */
#define EPD_TUNE_FMODE_DEFAULT   1     /* that full refresh: 0 factory flash, 1 own clean        */
#define EPD_TUNE_CLEAN_DEFAULT   10    /* own clean: scans to the opposite colour, then back     */
#define EPD_TUNE_SWEEP_DEFAULT   8     /* whole-panel polish every this many updates (0 = off)   */
#define EPD_TUNE_WHITEN_DEFAULT  0     /* whitener: white scans over the whole panel when quiet  */
/* the SPI clock is the overlay's mipi-max-frequency */

/* ---- clean-up policy (CONFIG_KORZ_EPD_REFRESH, the partial-update display without the fast driver) ---- */
#define EPD_FULL_IDLE_S          20    /* clean up this many seconds after the last change        1..3600 */
#define EPD_FULL_AFTER_CHANGES   12    /* ... or after this many changes in a row (0 = only when idle)  0..1000 */

/* ---- the status screen (CONFIG_KORZ_EPD_SIDES) ---- */
#define EPD_ICON_CAL_BLINK_MS    1500  /* the caliper search icon blinks this often while the caliper is hunted, ms; 0 = steady   0, 500..10000 */
#define EPD_SIDES_POLL_MS        500   /* how often the connection of the halves is checked, ms  100..5000 */

/* ---- live tuning from the keyboard ---- */
#define EPD_TUNE_ENABLE          1     /* 0: &epdt is not built in, the driver always runs on the
                                          defaults above (use it to rule the live tuning out as
                                          the cause of a problem)                             */

/* ===========================================================================
 * HOW IT WORKS
 *   &epdt EPDT_BLACK EPDT_UP   (and EPDT_DOWN) changes one setting by one step, within MIN..MAX.
 *   &epdt EPDT_BLACK EPDT_DEFAULT   puts that one back, &epdt EPDT_ALL EPDT_DEFAULT all of them.
 *   &epdt EPDT_ALL EPDT_TYPE   types the settings into the computer, e.g.
 *                              "b8 w8 p6 d400 f2 r128 n60 s4000 e8 h0 c10 m1": copy them to the EPD_TUNE_*_DEFAULT lines above when happy.
 *   &epdt EPDT_ALL EPDT_FLASH_NOW   full refresh now, the kind FMODE picks (to compare 0 and 1).
 *   &epdt EPDT_ALL EPDT_TEST   inverts the whole screen and back, using the current settings,
 *                              so you can judge contrast, speed and ghosting.
 *   The values live in RAM only: a reset or power-off brings back the boot values, which are the
 *   EPD_TUNE_*_DEFAULT above and, for the SPI clock, the overlay's mipi-max-frequency.
 *   The limits below are the only safety net: nothing is checked against what the panel can take.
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
 *   SWEEP  Every this many fast updates the quiet-time polish covers the whole panel, not just
 *     what changed: icons that never move get driven back to full black and white, no flash.
 *     Uses the POLISH count. Low = cleaner static parts, more work when quiet. 0 = off.
 *   WHITEN  The whitener: when the screen is quiet (after DELAY and the polish), every white
 *     pixel of the whole panel gets this many scans toward white; black ones are not touched.
 *     Fights the grey "dirty white" background. 0 = off. Too many: the black edges of icons
 *     get eaten a little (white bleeds in) and the whites can look over-driven.
 *   FMODE / CLEAN  What the FLASH refresh (and &epdt EPDT_ALL EPDT_FLASH_NOW) does. 0 = the
 *     factory flash (its own waveform and voltages). 1 = own clean: every pixel driven to the
 *     opposite colour, then back, CLEAN scans each way, with the same waveform as the fast
 *     updates, so nothing is left unbalanced. More CLEAN = deeper clean, longer flash.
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

#define EPD_TUNE_SWEEP_MIN    0
#define EPD_TUNE_SWEEP_MAX    200
#define EPD_TUNE_SWEEP_STEP   1

#define EPD_TUNE_WHITEN_MIN   0
#define EPD_TUNE_WHITEN_MAX   40
#define EPD_TUNE_WHITEN_STEP  1

#define EPD_TUNE_CLEAN_MIN    1
#define EPD_TUNE_CLEAN_MAX    60
#define EPD_TUNE_CLEAN_STEP   1

#define EPD_TUNE_FLASH_MIN    0
#define EPD_TUNE_FLASH_MAX    1000
#define EPD_TUNE_FLASH_STEP   10

/* the border register steps through this list, from the first value to the last */
#define EPD_TUNE_BORDER_LIST  0x00, 0x01, 0x02, 0x03, 0x05, 0x3C, 0x40, 0x70, 0x80, 0xC0

/* the SPI clock steps through this list (kHz), lowest first */
#define EPD_TUNE_SPI_LIST_KHZ 1000, 2000, 4000, 8000, 10000, 16000, 20000, 24000, 32000
