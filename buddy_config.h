/* ===========================================================================
 * buddy_config.h - the desk buddy (eyes) of the e-paper. Copy it to your ZMK config folder
 * (config/buddy_config.h, next to epd_tune_config.h). Without it the values written here are used.
 * Switch the whole thing off with CONFIG_KORZ_EPD_BUDDY=n in korzdongle.conf; nothing else is needed.
 *
 * THE DAY OF THE EYES (times count from the last activity: a key press, or movement of the dongle
 * when the korz-imu module is present)
 *   WANDER_AFTER_S   no activity: the eyes appear and look around, blinking now and then
 *   WANDER_S         ... for this long, then they get sleepy and close (with a z)
 *   SLEEP_S          ... for this long, then the screen goes black and rests
 *   movement          surprised eyes (SURPRISE_S), then random moods for PLAY_S, then the normal screen
 *   interrupt         ESC (or any key, see below) or the interrupt layer going active: the normal
 *                     screen comes back at once
 * With the defaults the screen is black after 300 + 30 + 60 = 6.5 minutes.
 * =========================================================================== */

#define BUDDY_ENABLE_AT_BOOT      1    /* 0: off until &buddy BUDDY_ON                              */
#define BUDDY_WANDER_AFTER_S      300  /* quiet time before the eyes appear                         */
#define BUDDY_WANDER_S            30   /* wandering eyes                                            */
#define BUDDY_SLEEP_S             60   /* sleeping eyes, then black                                 */
#define BUDDY_SURPRISE_S          2    /* surprised eyes on waking                                  */
#define BUDDY_PLAY_S              10   /* random moods after the surprise                           */
#define BUDDY_MANUAL_S            30   /* a mood chosen with &buddy BUDDY_MOOD stays this long      */

/* what brings the normal screen back while the eyes are showing */
#define BUDDY_ANY_KEY_INTERRUPTS  1    /* 1: any key press; 0: only the key and layer below         */
#define BUDDY_INTERRUPT_KEY       0x29 /* HID usage of the key that interrupts: 0x29 = ESC (0 = none) */
#define BUDDY_INTERRUPT_LAYER     2    /* a layer that interrupts when it becomes active (-1 = none): the mouse layer */

/* e-paper friendly pacing: every new pose is one partial refresh, so keep them apart */
#define BUDDY_MIN_FRAME_MS        800  /* never draw faster than this                               */
#define BUDDY_LOOK_MIN_MS         1500 /* the eyes look somewhere else after this long ...          */
#define BUDDY_LOOK_MAX_MS         3500 /* ... to this long                                          */
#define BUDDY_BLINK_MIN_MS        2500 /* a blink every ... */
#define BUDDY_BLINK_MAX_MS        6000 /* ... to ...        */

/* colours. Shades are 0 (black) to 255 (white), written for the normal look: light eyes on a dark screen.
 * BUDDY_INVERT 1 swaps them (dark eyes on a light screen), the usual choice for e-paper. A mid grey only
 * shows as grey if the panel driver draws greys; a 1-bit panel turns it into black or white. */
#define BUDDY_INVERT              1    /* 0: light eyes on dark (OLED); 1: dark eyes on light (e-paper) */
#define BUDDY_EYE_SHADE           255  /* the eyes (and the zZ)                                     */
#define BUDDY_BG_SHADE            0    /* the screen behind them (also the lids and the smile)      */

/* the eyes, in pixels on the 200 x 200 screen */
#define BUDDY_EYE_W               64
#define BUDDY_EYE_H               72
#define BUDDY_EYE_GAP             24
#define BUDDY_EYE_RADIUS          22
#define BUDDY_EYE_CENTER_Y        100
