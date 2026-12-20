/*
 * korz-epaper: fast e-paper drive, the part that knows the SSD1681 and nothing about Zephyr.
 *
 * The picture to show (target) is compared with the picture on the panel (shown). Only the
 * pixels that differ are driven, each for a number of short one-frame scans (a "pulse budget"),
 * then one all-hold scan ends the drive. The panel's two memory planes are used as a 2-bit
 * instruction per pixel: 00 hold, 10 drive to black, 01 drive to white.
 *
 * The Zephyr side (drivers/korz_ssd1681_fast.c) gives this file a way to send commands and wait
 * for BUSY; the host test (tests/host) gives it a simulated controller.
 *
 * Idea after kuslota's InkBoy (MIT), https://github.com/kuslota/InkBoy. Waveform table: Waveshare
 * (see NOTICE.md).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EPD_W        200
#define EPD_H        200
#define EPD_PAGES    (EPD_H / 8)       /* a page is 8 rows, one byte per column */
#define EPD_PLANE    (EPD_W * EPD_PAGES) /* 5000 bytes: [page][column], like LVGL's vertical tiling */
#define EPD_CHUNK    400               /* bytes per SPI write while streaming a plane */

/* a rectangle in pages (8 rows) and columns; empty when p0 > p1 */
struct epd_box {
	int16_t p0, p1;
	int16_t c0, c1;
};

struct epd_io {
	/* send one command with its data (data may be NULL when len is 0); 0 on success */
	int (*cmd)(void *ctx, uint8_t cmd, const uint8_t *data, size_t len);
	/* wait until BUSY is low; negative on timeout */
	int (*wait_idle)(void *ctx, uint32_t timeout_ms);
	uint32_t (*now_ms)(void *ctx);
	/* optional: true when a drive that can be cut short should stop (a new picture is waiting) */
	bool (*should_abort)(void *ctx);
	void *ctx;
};

struct epd_cfg {
	bool rotated180;      /* panel mounted turned by 180 degrees */
	uint8_t black_pulses; /* scans a pixel changing to black is driven (1..24) */
	uint8_t white_pulses; /* the same for white */
	uint8_t polish_pulses; /* extra scans of the polish pass; 0 = no polish */
	uint8_t frame_rate;   /* frame-rate code of the one-frame waveform, 0..7 (2 = stock) */
	uint8_t border_fast;  /* data of command 0x3C during fast drive */
	uint8_t border_full;  /* ... and during the flashing full refresh */
	uint8_t tssv;         /* temperature sensor selection for the full refresh; 0 = fixed 25 C */
};

struct epd_stats {
	uint32_t pixels;  /* pixels that changed */
	uint32_t scans;   /* scans sent, the closing hold scan included */
	uint32_t bytes;   /* plane bytes sent over SPI */
	uint32_t ms;      /* time the drive took */
	struct epd_box box;
};

struct epd {
	struct epd_io io;
	struct epd_cfg cfg;

	uint8_t target[EPD_PLANE]; /* what should be on the panel; 1 = white, 0 = black */
	uint8_t shown[EPD_PLANE];  /* what is on the panel */
	uint8_t chunk[EPD_CHUNK];

	struct epd_box ram;    /* where the controller's planes may hold something other than zero */
	struct epd_box polish; /* area that wants a polish pass */
	bool panel_known;      /* false until the first full refresh, and after an error */
	bool session_ok;       /* fast waveform and registers are loaded */
	bool analog_on;
	uint8_t rot;               /* the picture is turned by rot quarter turns clockwise when written (0..3) */
	bool whiten_pending;   /* the whitener has not run since the last drive */
	uint32_t updates_since_flash;
	struct epd_stats last;
	uint32_t bytes_total;
};

void epd_init(struct epd *e, const struct epd_io *io, const struct epd_cfg *cfg);

/* Copy a window of the picture in (vertical tiling, MSB first, pitch == width, y and h multiples
 * of 8). Nothing is sent to the panel. -EINVAL for a window that does not fit. */
int epd_write(struct epd *e, int x, int y, int w, int h, const uint8_t *buf);

/* picture differs from the panel (or the panel was never refreshed) */
bool epd_has_changes(const struct epd *e);

/* Bring the panel to the picture: a flashing full refresh the first time, then a pixel drive of
 * just the changes. 0 on success. After an error call epd_lost(). */
int epd_commit(struct epd *e);

/* Extra scans over the area that changed, so blacks and whites reach full depth. Stops early when
 * io.should_abort() says so. Does nothing while the picture has uncommitted changes. */
int epd_polish(struct epd *e);
bool epd_polish_pending(const struct epd *e);
/* Turn the picture that epd_write receives by 0, 90, 180 or 270 degrees clockwise (the panel is
 * square). It applies to what is written afterwards: write the whole picture again. */
void epd_set_rotation(struct epd *e, int degrees);

/* The next polish covers the whole panel, so the pixels that never change (and only drift under
 * the scans of the others) are driven back to their own colour too. */
void epd_polish_all(struct epd *e);

/* Whitener: every white pixel of the whole panel gets this many extra scans toward white, the black
 * ones are not touched. Keeps the background clean. Pending after each drive; stops early when
 * io.should_abort() says so (stays pending). Does nothing while the picture has uncommitted changes. */
int epd_whiten(struct epd *e, int pulses);
bool epd_whiten_pending(const struct epd *e);

/* Own full refresh with the fast waveform: every pixel is driven to the opposite colour, then back to
 * its own, `pulses` scans each. A visible flash like the factory one, but every pixel gets the same
 * push both ways (no charge left behind) and the panel keeps the fast waveform's voltages.
 * Falls back to epd_flash() when the panel was never refreshed. Not cut short. */
int epd_clean(struct epd *e, int pulses);

/* The stock flashing full refresh of the whole picture. */
int epd_flash(struct epd *e);
bool epd_flash_due(const struct epd *e, unsigned int after_updates);

/* switch the panel's analog supply off (the picture stays) */
int epd_power_off(struct epd *e);

/* something failed: forget what we believed about the panel so the next commit starts clean */
void epd_lost(struct epd *e);

/* the settings in epd.cfg were changed while running: the next update reloads the waveform and
 * registers (frame rate, border). Pulse counts need nothing. The analog supply should be off. */
void epd_reconfigure(struct epd *e);

/* invert the picture (black <-> white); twice gives the original back. For a visible test. */
void epd_invert(struct epd *e);

/* the one-frame waveform, for the host test: 159 bytes (153 of LUT + end option, gate, 3 source,
 * VCOM) */
void epd_build_waveform(uint8_t out[159], uint8_t frame_rate);
