#include "fake_ssd1681.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define SCAN_US   20000u
#define POWERUP_US 90000u
#define FLASH_US  2000000u

static void fail(struct fake *f, const char *fmt, ...)
{
	va_list ap;

	if (!f->errors) {
		va_start(ap, fmt);
		vsnprintf(f->first_error, sizeof(f->first_error), fmt, ap);
		va_end(ap);
	}
	f->errors++;
}

void fake_init(struct fake *f, unsigned spi_khz)
{
	memset(f, 0, sizeof(*f));
	f->spi_khz = spi_khz;
	f->entry = 0x03; /* power-on default */
	f->xs = 0; f->xe = 24; f->ys = 0; f->ye = 199;
}

void fake_clear_pulses(struct fake *f)
{
	memset(f->pulse_w, 0, sizeof(f->pulse_w));
	memset(f->pulse_b, 0, sizeof(f->pulse_b));
}

uint32_t fake_now_ms(void *ctx)
{
	struct fake *f = ctx;

	return (uint32_t)(f->now_us / 1000);
}

int fake_wait_idle(void *ctx, uint32_t timeout_ms)
{
	struct fake *f = ctx;

	(void)timeout_ms;
	if (f->now_us < f->busy_until_us) {
		f->now_us = f->busy_until_us;
	}
	return 0;
}

void fake_lut_info(const uint8_t lut[153], int which, struct lut_info *out)
{
	memset(out, 0, sizeof(*out));
	for (int g = 0; g < 12; g++) {
		uint8_t vs = lut[which * 12 + g];
		const uint8_t *tp = &lut[60 + g * 7];
		unsigned rp = tp[6];

		for (int ph = 0; ph < 4; ph++) {
			unsigned code = (vs >> (6 - 2 * ph)) & 3;
			unsigned frames = tp[ph] * (rp + 1);

			out->drive_frames[code] += frames;
			if (which == 0) {
				out->total_frames += frames;
			}
		}
	}
}

/* move the address counter one byte on, as the entry mode says */
static void advance(struct fake *f)
{
	bool x_inc = f->entry & 1;
	bool y_inc = f->entry & 2;
	bool y_first = f->entry & 4;
	int *a = y_first ? &f->yc : &f->xc;
	int *b = y_first ? &f->xc : &f->yc;
	bool a_inc = y_first ? y_inc : x_inc;
	bool b_inc = y_first ? x_inc : y_inc;
	int a_start = y_first ? f->ys : f->xs, a_end = y_first ? f->ye : f->xe;
	int b_start = y_first ? f->xs : f->ys, b_end = y_first ? f->xe : f->ye;

	if (*a == a_end) {
		*a = a_start;
		if (*b == b_end) {
			*b = b_start;
		} else {
			*b += b_inc ? 1 : -1;
		}
	} else {
		*a += a_inc ? 1 : -1;
	}
}

static int in_window(const struct fake *f)
{
	int xlo = f->xs < f->xe ? f->xs : f->xe, xhi = f->xs < f->xe ? f->xe : f->xs;
	int ylo = f->ys < f->ye ? f->ys : f->ye, yhi = f->ys < f->ye ? f->ye : f->ys;

	return f->xc >= xlo && f->xc <= xhi && f->yc >= ylo && f->yc <= yhi;
}

static void activation(struct fake *f)
{
	switch (f->ctrl2) {
	case 0xC0:
		if (f->analog) {
			fail(f, "analog power on twice");
		}
		f->analog = true;
		f->power_ons++;
		f->busy_until_us = f->now_us + POWERUP_US;
		break;
	case 0x03:
		if (!f->analog) {
			fail(f, "analog power off while off");
		}
		f->analog = false;
		f->power_offs++;
		f->busy_until_us = f->now_us + 5000;
		break;
	case 0x0C: {
		struct lut_info w, b, h0, h3;

		if (!f->analog) {
			fail(f, "scan with the analog supply off");
		}
		if (!f->lut_loaded) {
			fail(f, "scan without a loaded waveform");
		}
		if (f->opt[5] & 0x40) {
			fail(f, "scan with RAM ping-pong on");
		}
		/* LUT = 2 * plane2 + plane1: 1 is to white, 2 is to black, 0 and 3 hold */
		fake_lut_info(f->lut, 1, &w);
		fake_lut_info(f->lut, 2, &b);
		fake_lut_info(f->lut, 0, &h0);
		fake_lut_info(f->lut, 3, &h3);
		if (w.drive_frames[2] != 1 || w.drive_frames[1] || w.drive_frames[3] ||
		    b.drive_frames[1] != 1 || b.drive_frames[2] || b.drive_frames[3] ||
		    h0.drive_frames[1] + h0.drive_frames[2] + h0.drive_frames[3] ||
		    h3.drive_frames[1] + h3.drive_frames[2] + h3.drive_frames[3] ||
		    h0.total_frames != 1) {
			fail(f, "waveform is not the one-frame hold/white/black table");
		}
		for (int i = 0; i < F_CELLS; i++) {
			uint8_t r = f->red[i], v = f->bw[i];

			if (r & v) {
				fail(f, "pixel with both planes set (LUT3) at cell %d", i);
			}
			for (int bit = 0; bit < 8; bit++) {
				int pix = i * 8 + bit;

				if (v & (1 << bit)) {
					f->pulse_w[pix]++;
				} else if (r & (1 << bit)) {
					f->pulse_b[pix]++;
				}
			}
		}
		f->scans++;
		f->busy_until_us = f->now_us + SCAN_US;
		if (f->on_scan) {
			f->on_scan(f, f->on_scan_user);
		}
		break;
	}
	case 0xF7:
		if (!f->temp_ok) {
			fail(f, "full refresh without a temperature source");
		}
		for (int i = 0; i < F_CELLS; i++) {
			for (int bit = 0; bit < 8; bit++) {
				f->flash_white[i * 8 + bit] = (f->bw[i] >> bit) & 1;
			}
		}
		f->analog = false;
		f->lut_loaded = false; /* the factory waveform replaces it */
		f->flashes++;
		f->busy_until_us = f->now_us + FLASH_US;
		break;
	case 0x80: /* clock on, for the temperature write */
	case 0x01:
		break;
	default:
		fail(f, "unknown update control 0x%02x", f->ctrl2);
	}
}

int fake_cmd(void *ctx, uint8_t cmd, const uint8_t *d, size_t n)
{
	struct fake *f = ctx;

	/* a command takes the command byte plus data on the wire */
	f->now_us += 40 + (uint64_t)(n + 1) * 8 * 1000 / f->spi_khz;

	if (f->now_us < f->busy_until_us) {
		fail(f, "command 0x%02x while BUSY", cmd);
	}
	f->cmd_count[cmd]++;
	f->cur_cmd = cmd;

	switch (cmd) {
	case 0x01:
		if (n != 3) fail(f, "0x01 length %zu", n);
		break;
	case 0x03: if (n == 1) f->gatev = d[0]; else fail(f, "0x03 length"); break;
	case 0x04: if (n == 3) memcpy(f->srcv, d, 3); else fail(f, "0x04 length"); break;
	case 0x11: if (n == 1) f->entry = d[0]; else fail(f, "0x11 length"); break;
	case 0x12:
		/* registers back to power-on values, the memory stays */
		f->analog = false;
		f->lut_loaded = false;
		f->temp_ok = false;
		f->entry = 0x03;
		memset(f->opt, 0, sizeof(f->opt));
		f->busy_until_us = f->now_us + 10000;
		break;
	case 0x18: if (n == 1) { f->tsel = d[0]; f->temp_ok = true; } break;
	case 0x1A: f->temp_ok = true; break;
	case 0x20: activation(f); break;
	case 0x22: if (n == 1) f->ctrl2 = d[0]; else fail(f, "0x22 length"); break;
	case 0x24:
	case 0x26:
		for (size_t i = 0; i < n; i++) {
			if (!in_window(f)) {
				fail(f, "memory write outside the window (x %d y %d)", f->xc, f->yc);
				break;
			}
			(cmd == 0x24 ? f->bw : f->red)[f->xc * F_Y + f->yc] = d[i];
			advance(f);
		}
		break;
	case 0x2C: if (n == 1) f->vcom = d[0]; break;
	case 0x32:
		if (n != 153) {
			fail(f, "waveform length %zu", n);
			break;
		}
		memcpy(f->lut, d, 153);
		f->lut_loaded = true;
		f->busy_until_us = f->now_us + 1000;
		break;
	case 0x37: if (n == 10) memcpy(f->opt, d, 10); else fail(f, "0x37 length"); break;
	case 0x3C: if (n == 1) f->border = d[0]; break;
	case 0x3F: if (n == 1) f->lutend = d[0]; break;
	case 0x44:
		if (n != 2) fail(f, "0x44 length");
		else { f->xs = d[0]; f->xe = d[1]; }
		if (f->xs > 24 || f->xe > 24) fail(f, "x window out of range");
		break;
	case 0x45:
		if (n != 4) fail(f, "0x45 length");
		else { f->ys = d[0] | d[1] << 8; f->ye = d[2] | d[3] << 8; }
		if (f->ys > 199 || f->ye > 199) fail(f, "y window out of range");
		break;
	case 0x4E: if (n == 1) f->xc = d[0]; else fail(f, "0x4E length"); break;
	case 0x4F: if (n == 2) f->yc = d[0] | d[1] << 8; else fail(f, "0x4F length"); break;
	default:
		fail(f, "command 0x%02x is not one the driver should send", cmd);
	}
	return 0;
}
