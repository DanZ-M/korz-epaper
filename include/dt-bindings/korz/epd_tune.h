/* korz-epaper: &epdt <what> <action>   (needs #include <dt-bindings/korz/epd_tune.h>) */
#pragma once

/* what */
#define EPDT_BLACK   0  /* drive passes toward black      */
#define EPDT_WHITE   1  /* drive passes toward white      */
#define EPDT_POLISH  2  /* extra passes when the screen is quiet */
#define EPDT_DELAY   3  /* quiet time before the polish, ms */
#define EPDT_FRAME   4  /* waveform frame rate code       */
#define EPDT_BORDER  5  /* border waveform value          */
#define EPDT_FLASH   6  /* full flashing refresh after this many fast updates */
#define EPDT_SPI     7  /* SPI clock, kHz                 */
#define EPDT_ALL     15 /* all of them (for DEFAULT, TYPE, TEST) */

/* action */
#define EPDT_UP      0  /* next higher value (a step, see epd_tune_config.h) */
#define EPDT_DOWN    1  /* next lower value */
#define EPDT_DEFAULT 2  /* back to the boot value (EPDT_ALL: every setting) */
#define EPDT_TYPE    3  /* EPDT_ALL: type the settings into the computer, to copy into Kconfig */
#define EPDT_TEST    4  /* EPDT_ALL: invert the whole screen and back, with the current settings */
