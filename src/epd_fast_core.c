/*
 * korz-epaper: fast e-paper drive for the SSD1681 (see epd_fast_core.h).
 *
 * Safety: only the commands listed in allowed() are ever sent. The ones that program the chip's
 * one-time memory (0x30, 0x36, 0x2A ...) are not in the list, and the waveform goes in through the
 * volatile command 0x32.
 */
#include "epd_fast_core.h"

#include <errno.h>
#include <string.h>

enum {
	C_GATE = 0x01,   /* driver output control */
	C_GATEV = 0x03,  /* gate driving voltage */
	C_SRCV = 0x04,   /* source driving voltage: VSH1, VSH2, VSL */
	C_ENTRY = 0x11,  /* data entry mode */
	C_RESET = 0x12,  /* software reset (keeps the memory) */
	C_TSEL = 0x18,   /* temperature sensor selection */
	C_TWRITE = 0x1A, /* temperature register */
	C_ACT = 0x20,    /* master activation */
	C_CTRL2 = 0x22,  /* display update control 2: what the activation does */
	C_RAM_BW = 0x24, /* plane 1 */
	C_RAM_R = 0x26,  /* plane 2 */
	C_VCOM = 0x2C,
	C_LUT = 0x32,    /* waveform, volatile */
	C_OPT = 0x37,    /* display option: bit 6 of byte 5 = RAM ping-pong */
	C_BORDER = 0x3C,
	C_LUTEND = 0x3F,
	C_XWIN = 0x44,
	C_YWIN = 0x45,
	C_XCUR = 0x4E,
	C_YCUR = 0x4F,
};

/* what the activation does (command 0x22) */
#define CTRL2_ANALOG_ON  0xC0 /* clock + analog supply on, nothing else */
#define CTRL2_ANALOG_OFF 0x03 /* analog supply + clock off */
#define CTRL2_SCAN       0x0C /* run the waveform in display mode 2, supply already on */
#define CTRL2_FULL       0xF7 /* load temperature + factory waveform, display mode 1, power cycle */

#define T_SCAN_MS   1000
#define T_POWER_MS  2000
#define T_RESET_MS  5000
#define T_FLASH_MS  20000

static const struct epd_box EMPTY = {1, 0, 1, 0};
static const struct epd_box FULL = {0, EPD_PAGES - 1, 0, EPD_W - 1};

/*
 * Waveshare's partial waveform for the 1.54" V2 panel (WF_PARTIAL_1IN54_0): 153 bytes of waveform,
 * then end option, gate voltage, VSH1, VSH2, VSL, VCOM. Waveshare e-Paper library, see NOTICE.md.
 *
 * Layout of the 153 bytes: 0..59 voltage per LUT (5 LUTs x 12 groups, 2 bits per phase A..D:
 * 00 VSS, 01 VSH1, 10 VSL, 11 VSH2); 60..143 timing, 7 bytes per group (TP A..D, SR AB, SR CD, RP);
 * 144..149 frame rate (a nibble per group); 150..152 XON.
 * The two memory planes pick the LUT of each pixel: LUT = 2 * plane2 + plane1, so
 *   00 -> LUT0 (hold)   01 -> LUT1 (to white, VSL)   10 -> LUT2 (to black, VSH1)   11 -> LUT3 (hold)
 */
static const uint8_t ws_partial[159] = {
	0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x00, 0x00, 0x00, 0x02, 0x17, 0x41,
	0xb0, 0x32, 0x28,
};

void epd_build_waveform(uint8_t out[159], uint8_t frame_rate)
{
	memcpy(out, ws_partial, 159);
	/* hold for the two planes that mean "no change": no voltage in the one group that stays */
	out[1] = 0;  /* LUT0, group 1 */
	out[37] = 0; /* LUT3, group 1 */
	/* one frame in total: group 0 has none, group 1 keeps its A phase and loses its B phase */
	out[60] = 0;
	out[68] = 0;
	/* frame rate of group 1 */
	out[144] = (uint8_t)((out[144] & 0xf8) | (frame_rate & 7));
}

/* ------------------------------------------------------------------ boxes */

static bool box_empty(const struct epd_box *b)
{
	return b->p0 > b->p1 || b->c0 > b->c1;
}

static struct epd_box box_union(const struct epd_box *a, const struct epd_box *b)
{
	struct epd_box u;

	if (box_empty(a)) {
		return *b;
	}
	if (box_empty(b)) {
		return *a;
	}
	u.p0 = a->p0 < b->p0 ? a->p0 : b->p0;
	u.p1 = a->p1 > b->p1 ? a->p1 : b->p1;
	u.c0 = a->c0 < b->c0 ? a->c0 : b->c0;
	u.c1 = a->c1 > b->c1 ? a->c1 : b->c1;
	return u;
}

/* bounding box of the pixels where the picture differs from the panel; returns how many */
static uint32_t diff_box(const struct epd *e, struct epd_box *out)
{
	struct epd_box b = EMPTY;
	uint32_t px = 0;

	b.p0 = EPD_PAGES;
	b.p1 = -1;
	b.c0 = EPD_W;
	b.c1 = -1;
	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			uint8_t d = (uint8_t)(e->target[p * EPD_W + c] ^ e->shown[p * EPD_W + c]);

			if (!d) {
				continue;
			}
			px += (uint32_t)__builtin_popcount(d);
			if (p < b.p0) {
				b.p0 = p;
			}
			if (p > b.p1) {
				b.p1 = p;
			}
			if (c < b.c0) {
				b.c0 = c;
			}
			if (c > b.c1) {
				b.c1 = c;
			}
		}
	}
	*out = px ? b : EMPTY;
	return px;
}

/* ------------------------------------------------------------------ commands */

static bool allowed(uint8_t cmd)
{
	switch (cmd) {
	case C_GATE: case C_GATEV: case C_SRCV: case C_ENTRY: case C_RESET: case C_TSEL:
	case C_TWRITE: case C_ACT: case C_CTRL2: case C_RAM_BW: case C_RAM_R: case C_VCOM:
	case C_LUT: case C_OPT: case C_BORDER: case C_LUTEND: case C_XWIN: case C_YWIN:
	case C_XCUR: case C_YCUR:
		return true;
	default:
		return false;
	}
}

static int tx(struct epd *e, uint8_t cmd, const uint8_t *data, size_t len)
{
	if (!allowed(cmd)) {
		return -EPERM;
	}
	e->bytes_total += (uint32_t)len;
	return e->io.cmd(e->io.ctx, cmd, data, len);
}

static int tx1(struct epd *e, uint8_t cmd, uint8_t value)
{
	return tx(e, cmd, &value, 1);
}

static int idle(struct epd *e, uint32_t timeout_ms)
{
	return e->io.wait_idle(e->io.ctx, timeout_ms);
}

static int activate(struct epd *e, uint8_t ctrl2, uint32_t timeout_ms)
{
	int r = tx1(e, C_CTRL2, ctrl2);

	if (r) {
		return r;
	}
	r = tx(e, C_ACT, NULL, 0);
	if (r) {
		return r;
	}
	return idle(e, timeout_ms);
}

/* ------------------------------------------------------------------ planes */

enum scan_kind {
	K_ZERO,  /* both planes zero: every pixel holds */
	K_DIFF,  /* the pixels that differ from the panel */
	K_ALL,   /* every pixel of the box, toward its own colour (polish) */
	K_INV,   /* every pixel of the box, toward the opposite colour (first half of the clean) */
	K_IMAGE, /* the picture itself, for the full refresh */
};

struct scan {
	enum scan_kind kind;
	bool white; /* drive pixels that are white in the picture */
	bool black;
	struct epd_box box; /* where pixels may be driven */
};

/* turned 180 degrees, the top row of a page is the last bit of the controller's byte */
static uint8_t rev8(uint8_t b)
{
	b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
	b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
	return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

/* One byte of a plane. Plane 1 (0x24) carries the "to white" instruction, plane 2 (0x26) "to black". */
static uint8_t plane_byte(const struct epd *e, const struct scan *s, int p, int c, bool black_plane)
{
	int idx = p * EPD_W + c;
	uint8_t t = e->target[idx];
	uint8_t d;

	if (s->kind == K_INV) {
		t = (uint8_t)~t; /* drive toward the opposite of the picture */
	}

	if (s->kind == K_ZERO) {
		return 0;
	}
	if (s->kind == K_IMAGE) {
		return e->cfg.rotated180 ? rev8(t) : t;
	}
	if (p < s->box.p0 || p > s->box.p1 || c < s->box.c0 || c > s->box.c1) {
		return 0;
	}
	if (black_plane ? !s->black : !s->white) {
		return 0;
	}
	d = (s->kind == K_ALL || s->kind == K_INV) ? 0xFF : (uint8_t)(t ^ e->shown[idx]);
	d = black_plane ? (uint8_t)(d & ~t) : (uint8_t)(d & t);
	return e->cfg.rotated180 ? rev8(d) : d;
}

/* memory window and cursor for a box, in the order the controller walks it */
static int set_window(struct epd *e, const struct epd_box *b)
{
	int xs, xe, ys, ye;
	uint8_t xw[2], yw[4], yc[2];
	int r;

	if (!e->cfg.rotated180) {
		xs = EPD_PAGES - 1 - b->p0;
		xe = EPD_PAGES - 1 - b->p1;
		ys = b->c0;
		ye = b->c1;
	} else {
		xs = b->p0;
		xe = b->p1;
		ys = EPD_W - 1 - b->c0;
		ye = EPD_W - 1 - b->c1;
	}
	xw[0] = (uint8_t)xs;
	xw[1] = (uint8_t)xe;
	yw[0] = (uint8_t)(ys & 0xff);
	yw[1] = (uint8_t)(ys >> 8);
	yw[2] = (uint8_t)(ye & 0xff);
	yw[3] = (uint8_t)(ye >> 8);
	yc[0] = yw[0];
	yc[1] = yw[1];

	/* X counts down and Y up (normal), or the reverse (turned 180); the counter runs along Y */
	r = tx1(e, C_ENTRY, e->cfg.rotated180 ? 0x05 : 0x06);
	if (r) {
		return r;
	}
	r = tx(e, C_XWIN, xw, 2);
	if (r) {
		return r;
	}
	r = tx(e, C_YWIN, yw, 4);
	if (r) {
		return r;
	}
	r = tx1(e, C_XCUR, (uint8_t)xs);
	if (r) {
		return r;
	}
	return tx(e, C_YCUR, yc, 2);
}

/* stream a plane for the window; the controller's counter carries on between chunks */
static int send_plane(struct epd *e, uint8_t cmd, const struct epd_box *win, const struct scan *s,
		      bool black_plane)
{
	size_t n = 0;
	int r = set_window(e, win);

	if (r) {
		return r;
	}
	for (int p = win->p0; p <= win->p1; p++) {
		int c = win->c0;
		int last = win->c1;

		for (;; c++) {
			e->chunk[n++] = plane_byte(e, s, p, c, black_plane);
			if (n == EPD_CHUNK) {
				r = tx(e, cmd, e->chunk, n);
				if (r) {
					return r;
				}
				n = 0;
			}
			if (c == last) {
				break;
			}
		}
	}
	return n ? tx(e, cmd, e->chunk, n) : 0;
}

/* one scan: both planes, then run the waveform */
static int do_scan(struct epd *e, const struct scan *s)
{
	/* also overwrite whatever the previous scan left outside this one's box */
	struct epd_box win = box_union(&s->box, &e->ram);
	int r;

	r = send_plane(e, C_RAM_BW, &win, s, false);
	if (r) {
		return r;
	}
	r = send_plane(e, C_RAM_R, &win, s, true);
	if (r) {
		return r;
	}
	e->ram = s->kind == K_ZERO ? EMPTY : s->box;
	e->last.scans++;
	return activate(e, CTRL2_SCAN, T_SCAN_MS);
}

/* ------------------------------------------------------------------ sessions */

/* load the one-frame waveform and registers; the analog supply stays off */
static int open_session(struct epd *e)
{
	uint8_t w[159];
	uint8_t gate[3] = {EPD_H - 1, 0, 0};
	uint8_t option[10] = {0}; /* byte 5 bit 6 = 0: RAM ping-pong off, both planes are instructions */
	int r;

	if (e->session_ok) {
		return 0;
	}
	epd_build_waveform(w, e->cfg.frame_rate);

	r = idle(e, T_RESET_MS);
	if (!r) {
		r = tx(e, C_RESET, NULL, 0);
	}
	if (!r) {
		r = idle(e, T_RESET_MS);
	}
	if (!r) {
		r = tx(e, C_GATE, gate, sizeof(gate));
	}
	if (!r) {
		r = tx(e, C_LUT, w, 153);
	}
	if (!r) {
		r = idle(e, T_POWER_MS);
	}
	if (!r) {
		r = tx1(e, C_LUTEND, w[153]);
	}
	if (!r) {
		r = tx1(e, C_GATEV, w[154]);
	}
	if (!r) {
		r = tx(e, C_SRCV, &w[155], 3);
	}
	if (!r) {
		r = tx1(e, C_VCOM, w[158]);
	}
	if (!r) {
		r = tx(e, C_OPT, option, sizeof(option));
	}
	if (!r) {
		r = tx1(e, C_BORDER, e->cfg.border_fast);
	}
	if (r) {
		return r;
	}
	e->analog_on = false;
	e->session_ok = true;
	return 0;
}

static int power_on(struct epd *e)
{
	int r;

	if (e->analog_on) {
		return 0;
	}
	r = activate(e, CTRL2_ANALOG_ON, T_POWER_MS);
	if (!r) {
		e->analog_on = true;
	}
	return r;
}

int epd_power_off(struct epd *e)
{
	int r;

	if (!e->analog_on) {
		return 0;
	}
	r = activate(e, CTRL2_ANALOG_OFF, T_POWER_MS);
	e->analog_on = false;
	return r;
}

/* ------------------------------------------------------------------ public */

void epd_init(struct epd *e, const struct epd_io *io, const struct epd_cfg *cfg)
{
	memset(e, 0, sizeof(*e));
	e->io = *io;
	e->cfg = *cfg;
	memset(e->target, 0xFF, sizeof(e->target));
	memset(e->shown, 0xFF, sizeof(e->shown));
	e->ram = FULL;
	e->polish = EMPTY;
}

void epd_lost(struct epd *e)
{
	e->panel_known = false;
	e->session_ok = false;
	e->analog_on = false;
	e->ram = FULL;
	e->polish = EMPTY;
	e->whiten_pending = false;
}

void epd_reconfigure(struct epd *e)
{
	e->session_ok = false;
	e->analog_on = false;
}

void epd_invert(struct epd *e)
{
	for (int i = 0; i < EPD_PLANE; i++) {
		e->target[i] = (uint8_t)~e->target[i];
	}
}

int epd_write(struct epd *e, int x, int y, int w, int h, const uint8_t *buf)
{
	if (!buf || w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > EPD_W || y + h > EPD_H ||
	    (y % 8) || (h % 8)) {
		return -EINVAL;
	}
	if (e->rot == 0) {
		for (int p = 0; p < h / 8; p++) {
			memcpy(&e->target[(y / 8 + p) * EPD_W + x], &buf[p * w], (size_t)w);
		}
		return 0;
	}
	/* turned: move the pixels one by one (the panel is square, so nothing falls outside) */
	for (int p = 0; p < h / 8; p++) {
		for (int c = 0; c < w; c++) {
			uint8_t b = buf[p * w + c];

			for (int bit = 0; bit < 8; bit++) {
				int px = x + c, py = y + p * 8 + bit, X, Y;
				bool white = (b >> (7 - bit)) & 1;
				uint8_t *t;
				uint8_t m;

				if (e->rot == 1) { /* 90 clockwise: the top left corner goes to the top right */
					X = EPD_W - 1 - py;
					Y = px;
				} else if (e->rot == 2) {
					X = EPD_W - 1 - px;
					Y = EPD_H - 1 - py;
				} else { /* 270 */
					X = py;
					Y = EPD_H - 1 - px;
				}
				t = &e->target[(Y / 8) * EPD_W + X];
				m = (uint8_t)(0x80 >> (Y & 7));
				*t = white ? (uint8_t)(*t | m) : (uint8_t)(*t & ~m);
			}
		}
	}
	return 0;
}

void epd_set_rotation(struct epd *e, int degrees)
{
	e->rot = (uint8_t)(((degrees % 360 + 360) % 360) / 90);
}

bool epd_has_changes(const struct epd *e)
{
	return !e->panel_known || memcmp(e->target, e->shown, EPD_PLANE) != 0;
}

int epd_commit(struct epd *e)
{
	struct epd_box box;
	uint32_t px, t0, b0;
	int pulses_b, pulses_w, n, r;

	if (!e->panel_known) {
		return epd_flash(e);
	}
	px = diff_box(e, &box);
	if (!px) {
		return 0;
	}

	t0 = e->io.now_ms(e->io.ctx);
	b0 = e->bytes_total;
	memset(&e->last, 0, sizeof(e->last));

	r = open_session(e);
	if (!r) {
		r = power_on(e);
	}
	if (r) {
		return r;
	}

	pulses_b = e->cfg.black_pulses ? e->cfg.black_pulses : 1;
	pulses_w = e->cfg.white_pulses ? e->cfg.white_pulses : 1;
	n = pulses_b > pulses_w ? pulses_b : pulses_w;

	for (int k = 0; k < n && !r; k++) {
		struct scan s = {K_DIFF, k < pulses_w, k < pulses_b, box};

		r = do_scan(e, &s);
	}
	if (!r) {
		/* the closing scan: every pixel holds, so the waveform ends cleanly */
		struct scan s = {K_ZERO, false, false, box};

		r = do_scan(e, &s);
	}
	if (r) {
		return r;
	}

	memcpy(e->shown, e->target, EPD_PLANE);
	e->polish = box_union(&e->polish, &box);
	e->whiten_pending = true;
	e->updates_since_flash++;
	e->last.pixels = px;
	e->last.bytes = e->bytes_total - b0;
	e->last.ms = e->io.now_ms(e->io.ctx) - t0;
	e->last.box = box;
	return 0;
}

bool epd_polish_pending(const struct epd *e)
{
	return e->cfg.polish_pulses && !box_empty(&e->polish);
}

int epd_polish(struct epd *e)
{
	struct epd_box box, none;
	uint32_t t0, b0;
	bool complete = true;
	int r;

	if (box_empty(&e->polish)) {
		return 0;
	}
	if (!e->cfg.polish_pulses) {
		e->polish = EMPTY;
		return 0;
	}
	/* never drive toward a picture the panel has not been brought to yet */
	if (!e->panel_known || diff_box(e, &none)) {
		return 0;
	}
	box = e->polish;
	t0 = e->io.now_ms(e->io.ctx);
	b0 = e->bytes_total;
	memset(&e->last, 0, sizeof(e->last));

	r = open_session(e);
	if (!r) {
		r = power_on(e);
	}
	for (int k = 0; k < e->cfg.polish_pulses && !r; k++) {
		struct scan s = {K_ALL, true, true, box};

		if (e->io.should_abort && e->io.should_abort(e->io.ctx)) {
			complete = false;
			break;
		}
		r = do_scan(e, &s);
	}
	if (!r && e->last.scans) {
		struct scan s = {K_ZERO, false, false, box};

		r = do_scan(e, &s);
	}
	if (r) {
		return r;
	}
	if (complete) {
		e->polish = EMPTY;
	}
	e->last.bytes = e->bytes_total - b0;
	e->last.ms = e->io.now_ms(e->io.ctx) - t0;
	e->last.box = box;
	return 0;
}

void epd_polish_all(struct epd *e)
{
	if (e->panel_known) {
		e->polish = FULL;
	}
}

bool epd_whiten_pending(const struct epd *e)
{
	return e->whiten_pending;
}

int epd_whiten(struct epd *e, int pulses)
{
	struct epd_box none;
	uint32_t t0, b0;
	bool complete = true;
	int r;

	if (!e->whiten_pending) {
		return 0;
	}
	if (pulses <= 0) {
		e->whiten_pending = false;
		return 0;
	}
	if (!e->panel_known || diff_box(e, &none)) {
		return 0;
	}
	t0 = e->io.now_ms(e->io.ctx);
	b0 = e->bytes_total;
	memset(&e->last, 0, sizeof(e->last));

	r = open_session(e);
	if (!r) {
		r = power_on(e);
	}
	for (int k = 0; k < pulses && !r; k++) {
		struct scan s = {K_ALL, true, false, FULL};

		if (e->io.should_abort && e->io.should_abort(e->io.ctx)) {
			complete = false;
			break;
		}
		r = do_scan(e, &s);
	}
	if (!r && e->last.scans) {
		struct scan s = {K_ZERO, false, false, FULL};

		r = do_scan(e, &s);
	}
	if (r) {
		return r;
	}
	if (complete) {
		e->whiten_pending = false;
	}
	e->last.bytes = e->bytes_total - b0;
	e->last.ms = e->io.now_ms(e->io.ctx) - t0;
	e->last.box = FULL;
	return 0;
}

int epd_clean(struct epd *e, int pulses)
{
	uint32_t t0, b0;
	int r;

	if (!e->panel_known) {
		return epd_flash(e);
	}
	if (pulses < 1) {
		pulses = 1;
	}
	t0 = e->io.now_ms(e->io.ctx);
	b0 = e->bytes_total;
	memset(&e->last, 0, sizeof(e->last));

	r = open_session(e);
	if (!r) {
		r = power_on(e);
	}
	/* opposite colour, then the picture: the same number of scans each way for every pixel */
	for (int k = 0; k < pulses && !r; k++) {
		struct scan s = {K_INV, true, true, FULL};

		r = do_scan(e, &s);
	}
	for (int k = 0; k < pulses && !r; k++) {
		struct scan s = {K_ALL, true, true, FULL};

		r = do_scan(e, &s);
	}
	if (!r) {
		struct scan s = {K_ZERO, false, false, FULL};

		r = do_scan(e, &s);
	}
	if (r) {
		return r;
	}
	memcpy(e->shown, e->target, EPD_PLANE);
	e->polish = EMPTY;
	e->whiten_pending = false;
	e->updates_since_flash = 0;
	e->last.bytes = e->bytes_total - b0;
	e->last.ms = e->io.now_ms(e->io.ctx) - t0;
	e->last.box = FULL;
	return 0;
}

bool epd_flash_due(const struct epd *e, unsigned int after_updates)
{
	return after_updates && e->panel_known && e->updates_since_flash >= after_updates;
}

/* The stock full refresh: factory waveform, whole picture, the panel flashes. */
int epd_flash(struct epd *e)
{
	static const uint8_t gate[3] = {EPD_H - 1, 0, 0};
	static const uint8_t t25[2] = {0x19, 0x00}; /* 25 C, 8.8 fixed point */
	struct scan s = {K_IMAGE, true, true, FULL};
	uint32_t t0 = e->io.now_ms(e->io.ctx);
	uint32_t b0 = e->bytes_total;
	int r;

	memset(&e->last, 0, sizeof(e->last));
	/* a reset puts the registers back and cuts the analog supply; the memory stays */
	e->session_ok = false;
	e->analog_on = false;
	e->ram = FULL; /* both planes hold something now */

	r = idle(e, T_RESET_MS);
	if (!r) {
		r = tx(e, C_RESET, NULL, 0);
	}
	if (!r) {
		r = idle(e, T_RESET_MS);
	}
	if (!r) {
		r = tx(e, C_GATE, gate, sizeof(gate));
	}
	if (!r) {
		if (e->cfg.tssv) {
			r = tx1(e, C_TSEL, e->cfg.tssv);
		} else {
			/* no sensor: load a fixed 25 C so the factory waveform can be chosen */
			r = activate(e, 0x80, T_POWER_MS);
			if (!r) {
				r = tx(e, C_TWRITE, t25, 2);
			}
			if (!r) {
				r = activate(e, 0x01, T_POWER_MS);
			}
		}
	}
	if (!r) {
		r = tx1(e, C_BORDER, e->cfg.border_full);
	}
	if (!r) {
		r = send_plane(e, C_RAM_BW, &FULL, &s, false);
	}
	if (!r) {
		r = activate(e, CTRL2_FULL, T_FLASH_MS);
	}
	if (r) {
		return r;
	}

	memcpy(e->shown, e->target, EPD_PLANE);
	e->panel_known = true;
	e->polish = EMPTY;
	e->whiten_pending = false;
	e->updates_since_flash = 0;
	e->last.scans = 1;
	e->last.bytes = e->bytes_total - b0;
	e->last.ms = e->io.now_ms(e->io.ctx) - t0;
	e->last.box = FULL;
	return 0;
}
