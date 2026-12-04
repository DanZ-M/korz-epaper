/*
 * A small model of the SSD1681 for the host test: command parsing, the memory planes with window
 * and address counter, the waveform bytes, the power state and a pulse counter per pixel.
 * It is strict: anything the real chip would not accept is an error the test sees.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define F_XBYTES 25
#define F_Y      200
#define F_CELLS  (F_XBYTES * F_Y)
#define F_PIXELS (F_CELLS * 8)

struct fake;
typedef void (*fake_scan_cb)(struct fake *f, void *user);

struct fake {
	/* time, microseconds */
	uint64_t now_us;
	uint64_t busy_until_us;
	unsigned spi_khz;

	/* registers */
	uint8_t entry;
	int xs, xe, ys, ye, xc, yc;
	uint8_t cur_cmd;
	uint8_t ctrl2;
	bool analog;
	bool lut_loaded;
	uint8_t lut[153];
	uint8_t lutend, gatev, srcv[3], vcom, border, tsel;
	uint8_t opt[10];
	bool temp_ok;

	/* memory: [x byte][y] */
	uint8_t bw[F_CELLS];
	uint8_t red[F_CELLS];

	/* panel: pulses seen per pixel since the test cleared them, and the last full-refresh colour */
	uint16_t pulse_w[F_PIXELS];
	uint16_t pulse_b[F_PIXELS];
	uint8_t flash_white[F_PIXELS];

	/* bookkeeping */
	unsigned cmd_count[256];
	unsigned scans, flashes, power_ons, power_offs;
	unsigned errors;
	char first_error[160];
	fake_scan_cb on_scan;
	void *on_scan_user;
};

void fake_init(struct fake *f, unsigned spi_khz);
void fake_clear_pulses(struct fake *f);

int fake_cmd(void *ctx, uint8_t cmd, const uint8_t *data, size_t len);
int fake_wait_idle(void *ctx, uint32_t timeout_ms);
uint32_t fake_now_ms(void *ctx);

/* the frames of drive (and total frames) a LUT gives, read from the 153 bytes */
struct lut_info {
	unsigned drive_frames[4]; /* by voltage code: 0 VSS, 1 VSH1, 2 VSL, 3 VSH2 */
	unsigned total_frames;
};
void fake_lut_info(const uint8_t lut[153], int which_lut, struct lut_info *out);
