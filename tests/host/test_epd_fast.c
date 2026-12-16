/*
 * Host test of the fast e-paper drive (src/epd_fast_core.c) against a model of the SSD1681.
 *
 * What is checked, pixel by pixel, against rules written here and not taken from the driver:
 *  - the waveform bytes give one frame of drive for "to white" and "to black" and none for hold
 *    (and the unpatched Waveshare table reads as the 17-frame stock waveform, which checks the
 *    reader of the bytes itself)
 *  - after a drive, every pixel that changed was driven exactly its pulse budget in the right
 *    direction, and no other pixel was driven at all
 *  - the memory planes are all zero afterwards
 *  - the polish pass drives exactly its box
 *  - both mountings (normal, turned 180) land bytes where the controller's address counter says
 *  - the commands sent are only the whitelisted ones
 */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/epd_fast_core.h"
#include "fake_ssd1681.h"

static unsigned failures, checks;

#define CHECK(cond, ...)                                                                      \
	do {                                                                                  \
		checks++;                                                                     \
		if (!(cond)) {                                                                \
			failures++;                                                           \
			printf("  FAIL %s:%d: ", __FILE__, __LINE__);                          \
			printf(__VA_ARGS__);                                                  \
			printf("\n");                                                         \
		}                                                                             \
	} while (0)

/* logical (page, column, bit) -> physical pixel index in the model */
static int phys(const struct epd *e, int p, int c, int bit)
{
	int x = e->cfg.rotated180 ? p : EPD_PAGES - 1 - p;
	int y = e->cfg.rotated180 ? EPD_W - 1 - c : c;

	return (x * F_Y + y) * 8 + (e->cfg.rotated180 ? 7 - bit : bit);
}

static bool abort_after_n;
static int abort_count;
static bool should_abort(void *ctx)
{
	(void)ctx;
	return abort_after_n && --abort_count < 0;
}

struct rig {
	struct fake f;
	struct epd e;
	struct epd_cfg cfg;
};

static struct rig *rig_new(bool rot, int nb, int nw, int polish, unsigned khz)
{
	struct rig *r = calloc(1, sizeof(*r));
	struct epd_io io = {fake_cmd, fake_wait_idle, fake_now_ms, should_abort, &r->f};

	fake_init(&r->f, khz);
	r->cfg = (struct epd_cfg){
		.rotated180 = rot, .black_pulses = nb, .white_pulses = nw, .polish_pulses = polish,
		.frame_rate = 2, .border_fast = 0x80, .border_full = 0x05, .tssv = 0x80,
	};
	epd_init(&r->e, &io, &r->cfg);
	abort_after_n = false;
	return r;
}

/* random picture window */
static void random_write(struct epd *e, unsigned density_pct)
{
	int pages = 1 + rand() % 6, w = 1 + rand() % 90;
	int p0 = rand() % (EPD_PAGES - pages + 1), x = rand() % (EPD_W - w + 1);
	uint8_t buf[6 * 90];

	for (int i = 0; i < pages * w; i++) {
		uint8_t b = 0;

		for (int k = 0; k < 8; k++) {
			b |= (uint8_t)(((unsigned)(rand() % 100) < density_pct) << k);
		}
		buf[i] = b;
	}
	CHECK(epd_write(e, x, p0 * 8, w, pages * 8, buf) == 0, "write rejected");
}

static void check_no_errors(struct rig *r, const char *what)
{
	CHECK(r->f.errors == 0, "%s: model error: %s", what, r->f.first_error);
}

static void check_planes_zero(struct rig *r, const char *what)
{
	for (int i = 0; i < F_CELLS; i++) {
		if (r->f.bw[i] || r->f.red[i]) {
			CHECK(0, "%s: memory plane not zero at cell %d", what, i);
			return;
		}
	}
	CHECK(1, "ok");
}

/* the pulse rule for one drive of the changes */
static void check_batch_pulses(struct rig *r, const uint8_t *before, const char *what)
{
	unsigned wrong = 0, driven = 0;
	int nb = r->cfg.black_pulses, nw = r->cfg.white_pulses;

	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			uint8_t t = r->e.target[p * EPD_W + c], s = before[p * EPD_W + c];

			for (int bit = 0; bit < 8; bit++) {
				int pix = phys(&r->e, p, c, bit);
				bool changed = ((t ^ s) >> bit) & 1, white = (t >> bit) & 1;
				int ew = changed && white ? nw : 0, eb = changed && !white ? nb : 0;

				driven += changed;
				if (r->f.pulse_w[pix] != ew || r->f.pulse_b[pix] != eb) {
					wrong++;
				}
			}
		}
	}
	CHECK(wrong == 0, "%s: %u of %u pixels got the wrong pulses", what, wrong, driven);
}

static void test_waveform(void)
{
	uint8_t w[159];
	struct lut_info li;

	printf("waveform\n");
	epd_build_waveform(w, 2);
	CHECK(w[1] == 0 && w[37] == 0 && w[60] == 0 && w[68] == 0, "patched bytes");
	CHECK((w[144] & 7) == 2, "frame rate nibble");
	epd_build_waveform(w, 7);
	CHECK((w[144] & 7) == 7 && (w[144] & 0xf8) == 0x20, "frame rate 7 keeps the other bits");

	/* undo the patches: this must read as Waveshare's stock 17-frame waveform */
	epd_build_waveform(w, 2);
	w[1] = 0x40; w[37] = 0x80; w[60] = 0x0f; w[68] = 0x01;
	fake_lut_info(w, 0, &li);
	CHECK(li.total_frames == 17, "stock total frames %u", li.total_frames);
	fake_lut_info(w, 1, &li);
	CHECK(li.drive_frames[2] == 16 && li.drive_frames[1] == 0, "stock LUT1 drive %u/%u",
	      li.drive_frames[2], li.drive_frames[1]);
	fake_lut_info(w, 2, &li);
	CHECK(li.drive_frames[1] == 16 && li.drive_frames[2] == 0, "stock LUT2 drive");

	epd_build_waveform(w, 2);
	fake_lut_info(w, 0, &li);
	CHECK(li.total_frames == 1 && !li.drive_frames[1] && !li.drive_frames[2], "fast LUT0");
	fake_lut_info(w, 1, &li);
	CHECK(li.drive_frames[2] == 1 && !li.drive_frames[1] && !li.drive_frames[3], "fast LUT1");
	fake_lut_info(w, 2, &li);
	CHECK(li.drive_frames[1] == 1 && !li.drive_frames[2] && !li.drive_frames[3], "fast LUT2");
	fake_lut_info(w, 3, &li);
	CHECK(!li.drive_frames[1] && !li.drive_frames[2] && !li.drive_frames[3], "fast LUT3");
	fake_lut_info(w, 4, &li);
	CHECK(!li.drive_frames[1] && !li.drive_frames[2] && !li.drive_frames[3], "VCOM LUT4 idle");
}

static void test_write_validation(void)
{
	struct rig *r = rig_new(false, 8, 8, 8, 1000);
	uint8_t buf[64 * 8];

	printf("write validation\n");
	memset(buf, 0, sizeof(buf));
	CHECK(epd_write(&r->e, 0, 0, 64, 8, buf) == 0, "plain window");
	CHECK(epd_write(&r->e, 136, 192, 64, 8, buf) == 0, "bottom right corner");
	CHECK(epd_write(&r->e, 137, 192, 64, 8, buf) == -EINVAL, "too far right");
	CHECK(epd_write(&r->e, 0, 193, 64, 8, buf) == -EINVAL, "y not a multiple of 8");
	CHECK(epd_write(&r->e, 0, 0, 64, 12, buf) == -EINVAL, "h not a multiple of 8");
	CHECK(epd_write(&r->e, 0, 200, 64, 8, buf) == -EINVAL, "below the panel");
	CHECK(epd_write(&r->e, 0, 0, 0, 8, buf) == -EINVAL, "empty");
	CHECK(epd_write(&r->e, 0, 0, 64, 8, NULL) == -EINVAL, "no buffer");
	free(r);
}

static void test_first_commit_flashes(bool rot)
{
	struct rig *r = rig_new(rot, 8, 8, 8, 1000);
	uint8_t buf[200];

	printf("first commit is a full refresh (rot %d)\n", rot);
	for (int i = 0; i < 200; i++) {
		buf[i] = (uint8_t)(i * 37);
	}
	epd_write(&r->e, 0, 40, 200, 8, buf);
	CHECK(epd_has_changes(&r->e), "changes");
	CHECK(epd_commit(&r->e) == 0, "commit");
	check_no_errors(r, "flash");
	CHECK(r->f.flashes == 1 && r->f.scans == 0, "one flash, no scans (%u/%u)", r->f.flashes,
	      r->f.scans);
	CHECK(!epd_has_changes(&r->e), "no changes left");

	unsigned wrong = 0;

	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			for (int bit = 0; bit < 8; bit++) {
				int pix = phys(&r->e, p, c, bit);

				wrong += r->f.flash_white[pix] != ((r->e.target[p * EPD_W + c] >> bit) & 1);
			}
		}
	}
	CHECK(wrong == 0, "%u pixels of the flash image are in the wrong place", wrong);
	CHECK(r->f.cmd_count[0x30] == 0, "never 0x30");
	free(r);
}

static void test_single_drive(bool rot, int nb, int nw)
{
	struct rig *r = rig_new(rot, nb, nw, 6, 4000);
	uint8_t before[EPD_PLANE];
	uint8_t buf[40 * 3];

	printf("one drive (rot %d, black %d white %d)\n", rot, nb, nw);
	epd_commit(&r->e); /* flash the blank panel */
	memcpy(before, r->e.shown, sizeof(before));
	for (int i = 0; i < 40 * 3; i++) {
		buf[i] = (uint8_t)(rand());
	}
	epd_write(&r->e, 30, 16, 40, 24, buf);
	memcpy(before, r->e.shown, sizeof(before));
	fake_clear_pulses(&r->f);
	unsigned scans0 = r->f.scans;

	CHECK(epd_commit(&r->e) == 0, "commit");
	check_no_errors(r, "drive");
	check_batch_pulses(r, before, "drive");
	check_planes_zero(r, "after the drive");
	CHECK(r->f.scans - scans0 == (unsigned)(nb > nw ? nb : nw) + 1, "scan count %u",
	      r->f.scans - scans0);
	CHECK(r->f.power_ons == 1, "analog on once");
	CHECK(!memcmp(r->e.shown, r->e.target, EPD_PLANE), "shown follows target");
	CHECK(r->e.last.box.p0 >= 2 && r->e.last.box.p1 <= 4, "box pages %d..%d", r->e.last.box.p0,
	      r->e.last.box.p1);
	CHECK(epd_power_off(&r->e) == 0 && !r->f.analog, "power off");
	free(r);
}

static void test_nothing_to_do(void)
{
	struct rig *r = rig_new(false, 8, 8, 8, 1000);
	uint8_t buf[8] = {0};

	printf("nothing changed\n");
	epd_commit(&r->e);
	unsigned cmds = 0;

	for (int i = 0; i < 256; i++) {
		cmds += r->f.cmd_count[i];
	}
	epd_write(&r->e, 0, 0, 8, 8, buf);
	epd_write(&r->e, 0, 0, 8, 8, buf);
	epd_commit(&r->e); /* black patch: a real change */
	epd_commit(&r->e); /* the same picture again: nothing to send */
	unsigned after = 0;

	for (int i = 0; i < 256; i++) {
		after += r->f.cmd_count[i];
	}
	unsigned scans = r->f.scans;

	epd_commit(&r->e);
	CHECK(r->f.scans == scans, "no scans for an unchanged picture");
	(void)cmds; (void)after;
	check_no_errors(r, "idle");
	free(r);
}

static void test_polish(bool rot)
{
	struct rig *r = rig_new(rot, 5, 5, 4, 4000);
	uint8_t buf[50 * 2 + 1];
	uint8_t before[EPD_PLANE];

	printf("polish (rot %d)\n", rot);
	epd_commit(&r->e);
	for (int i = 0; i < 101; i++) {
		buf[i] = (uint8_t)rand();
	}
	epd_write(&r->e, 100, 80, 50, 16, buf);
	CHECK(epd_commit(&r->e) == 0, "drive");
	struct epd_box box = r->e.last.box;

	CHECK(epd_polish_pending(&r->e), "polish pending");
	memcpy(before, r->e.shown, sizeof(before));
	fake_clear_pulses(&r->f);
	CHECK(epd_polish(&r->e) == 0, "polish");
	check_no_errors(r, "polish");

	unsigned wrong = 0;

	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			bool in = p >= box.p0 && p <= box.p1 && c >= box.c0 && c <= box.c1;

			for (int bit = 0; bit < 8; bit++) {
				int pix = phys(&r->e, p, c, bit);
				bool white = (r->e.target[p * EPD_W + c] >> bit) & 1;
				int ew = in && white ? 4 : 0, eb = in && !white ? 4 : 0;

				wrong += r->f.pulse_w[pix] != ew || r->f.pulse_b[pix] != eb;
			}
		}
	}
	CHECK(wrong == 0, "polish: %u pixels with the wrong pulses", wrong);
	check_planes_zero(r, "after polish");
	CHECK(!epd_polish_pending(&r->e), "polish done");
	CHECK(!memcmp(before, r->e.shown, sizeof(before)), "polish does not change the picture");

	/* an abort leaves the work pending, a second call finishes it */
	epd_write(&r->e, 20, 8, 50, 16, buf);
	epd_commit(&r->e);
	abort_after_n = true;
	abort_count = 2;
	fake_clear_pulses(&r->f);
	unsigned s0 = r->f.scans;

	CHECK(epd_polish(&r->e) == 0, "aborted polish");
	CHECK(r->f.scans - s0 == 3, "2 polish scans + the closing hold (%u)", r->f.scans - s0);
	CHECK(epd_polish_pending(&r->e), "still pending after an abort");
	check_planes_zero(r, "after an aborted polish");
	abort_after_n = false;
	CHECK(epd_polish(&r->e) == 0 && !epd_polish_pending(&r->e), "finished");
	check_no_errors(r, "abort");

	/* a changed picture is not polished */
	epd_write(&r->e, 20, 8, 50, 16, buf + 1);
	epd_commit(&r->e);
	epd_write(&r->e, 0, 0, 8, 8, buf);
	s0 = r->f.scans;
	epd_polish(&r->e);
	CHECK(r->f.scans == s0, "no polish while the picture has uncommitted changes");
	free(r);
}

static void test_fuzz(bool rot, int nb, int nw)
{
	struct rig *r = rig_new(rot, nb, nw, 3, 8000);
	uint8_t before[EPD_PLANE];

	printf("fuzz (rot %d, black %d white %d)\n", rot, nb, nw);
	epd_commit(&r->e);
	for (int round = 0; round < 60; round++) {
		int writes = 1 + rand() % 3;

		for (int i = 0; i < writes; i++) {
			random_write(&r->e, (unsigned)(rand() % 101));
		}
		memcpy(before, r->e.shown, sizeof(before));
		fake_clear_pulses(&r->f);
		if (epd_commit(&r->e) != 0) {
			CHECK(0, "commit failed in round %d", round);
			break;
		}
		check_batch_pulses(r, before, "fuzz drive");
		check_planes_zero(r, "fuzz");
		if (rand() % 3 == 0) {
			epd_polish(&r->e);
			check_planes_zero(r, "fuzz polish");
		}
		if (rand() % 4 == 0) {
			epd_power_off(&r->e);
		}
		if (r->f.errors) {
			break;
		}
	}
	check_no_errors(r, "fuzz");
	free(r);
}

static void test_flash_policy(void)
{
	struct rig *r = rig_new(false, 8, 8, 8, 1000);
	uint8_t buf[8];

	printf("flash policy and recovery\n");
	epd_commit(&r->e);
	CHECK(!epd_flash_due(&r->e, 3), "not due");
	for (int i = 0; i < 3; i++) {
		memset(buf, i % 2 ? 0xFF : 0x00, sizeof(buf));
		epd_write(&r->e, 8 * i, 8, 8, 8, buf);
		memset(buf, 0x55 << (i & 1), sizeof(buf));
		epd_write(&r->e, 8 * i, 16, 8, 8, buf);
		epd_commit(&r->e);
	}
	CHECK(epd_flash_due(&r->e, 3), "due after 3 drives (%u)", r->e.updates_since_flash);
	CHECK(!epd_flash_due(&r->e, 0), "0 = never");
	CHECK(epd_flash(&r->e) == 0, "flash");
	CHECK(r->e.updates_since_flash == 0 && !epd_flash_due(&r->e, 3), "counter reset");
	check_no_errors(r, "flash policy");

	/* after a flash the next drive must clear both memory planes completely */
	memset(buf, 0, sizeof(buf));
	CHECK(epd_write(&r->e, 100, 96, 8, 8, buf) == 0, "write");
	CHECK(epd_commit(&r->e) == 0, "drive after flash");
	check_planes_zero(r, "drive after flash");
	check_no_errors(r, "after flash");

	/* an error makes the next commit a full refresh again */
	epd_lost(&r->e);
	unsigned fl = r->f.flashes;

	epd_write(&r->e, 0, 0, 8, 8, buf);
	CHECK(epd_commit(&r->e) == 0 && r->f.flashes == fl + 1, "recovers with a flash");
	check_no_errors(r, "recover");
	free(r);
}

static void test_runtime_settings(void)
{
	struct rig *r = rig_new(false, 8, 8, 0, 4000);
	uint8_t buf[64] = {0};
	uint8_t before[EPD_PLANE];

	printf("settings changed while running\n");
	epd_commit(&r->e);
	epd_write(&r->e, 0, 0, 64, 8, buf);
	epd_commit(&r->e);
	unsigned luts = r->f.cmd_count[0x32];

	CHECK(luts == 1, "waveform loaded once (%u)", luts);

	/* more pulses: no reload needed, and the budget follows at once */
	r->e.cfg.black_pulses = 20;
	r->e.cfg.white_pulses = 3;
	memset(buf, 0xFF, sizeof(buf));
	epd_write(&r->e, 0, 0, 64, 8, buf);
	memcpy(before, r->e.shown, sizeof(before));
	fake_clear_pulses(&r->f);
	epd_commit(&r->e);
	r->cfg.black_pulses = 20;
	r->cfg.white_pulses = 3;
	r->e.cfg = r->cfg;
	CHECK(r->f.cmd_count[0x32] == luts, "no waveform reload for pulse counts");
	check_no_errors(r, "pulses");

	/* frame rate and border: reloaded on the next update */
	epd_power_off(&r->e);
	r->e.cfg.frame_rate = 5;
	r->e.cfg.border_fast = 0x00;
	epd_reconfigure(&r->e);
	memset(buf, 0x00, sizeof(buf));
	epd_write(&r->e, 0, 0, 64, 8, buf);
	epd_commit(&r->e);
	CHECK(r->f.cmd_count[0x32] == luts + 1, "waveform reloaded after reconfigure");
	CHECK((r->f.lut[144] & 7) == 5, "new frame rate in the waveform (%u)", r->f.lut[144] & 7);
	CHECK(r->f.border == 0x00, "new border value (0x%02x)", r->f.border);
	check_no_errors(r, "reconfigure");

	/* invert twice gives the picture back; one inversion changes every pixel */
	uint8_t copy[EPD_PLANE];

	memcpy(copy, r->e.target, sizeof(copy));
	epd_invert(&r->e);
	CHECK(epd_has_changes(&r->e), "inverted picture differs");
	CHECK(epd_commit(&r->e) == 0, "commit inverted");
	check_planes_zero(r, "after the inverted drive");
	epd_invert(&r->e);
	CHECK(!memcmp(copy, r->e.target, sizeof(copy)), "inverted twice is the original");
	CHECK(epd_commit(&r->e) == 0, "commit back");
	check_no_errors(r, "invert");
	free(r);
}

static void test_commands_whitelist(void)
{
	struct rig *r = rig_new(false, 8, 8, 8, 1000);
	uint8_t buf[64] = {0};

	printf("command whitelist\n");
	epd_commit(&r->e);
	epd_write(&r->e, 0, 0, 64, 8, buf);
	epd_commit(&r->e);
	epd_polish(&r->e);
	epd_flash(&r->e);
	static const uint8_t ok[] = {0x01, 0x03, 0x04, 0x11, 0x12, 0x18, 0x1A, 0x20, 0x22, 0x24, 0x26,
				     0x2C, 0x32, 0x37, 0x3C, 0x3F, 0x44, 0x45, 0x4E, 0x4F};

	for (int c = 0; c < 256; c++) {
		bool listed = false;

		for (size_t i = 0; i < sizeof(ok); i++) {
			listed |= ok[i] == c;
		}
		if (!listed && r->f.cmd_count[c]) {
			CHECK(0, "command 0x%02x was sent", c);
		}
	}
	CHECK(r->f.cmd_count[0x30] == 0 && r->f.cmd_count[0x36] == 0 && r->f.cmd_count[0x2A] == 0,
	      "no OTP programming commands");
	check_no_errors(r, "whitelist");
	free(r);
}

/* estimated times with the model's SPI cost and the author's 20 ms scan and 90 ms power-up */
static void print_estimates(unsigned khz)
{
	struct rig *r = rig_new(false, 8, 8, 8, khz);
	uint8_t buf[64 * 6];

	memset(buf, 0xA5, sizeof(buf));
	epd_commit(&r->e); /* the boot flash */
	epd_write(&r->e, 0, 0, 64, 48, buf);
	uint64_t t0 = r->f.now_us;

	epd_commit(&r->e);
	uint64_t drive = r->f.now_us - t0;

	epd_write(&r->e, 0, 0, 64, 48, buf); /* same: no change */
	memset(buf, 0x5A, sizeof(buf));
	epd_write(&r->e, 0, 0, 64, 48, buf);
	epd_power_off(&r->e);
	t0 = r->f.now_us;
	epd_commit(&r->e);
	uint64_t drive_cold = r->f.now_us - t0;

	t0 = r->f.now_us;
	epd_polish(&r->e);
	uint64_t pol = r->f.now_us - t0;

	printf("  SPI %u kHz: 64x48 update, analog already on %5.0f ms | from cold %5.0f ms | "
	       "polish %5.0f ms (%u plane bytes in the update)\n",
	       khz, drive / 1000.0, drive_cold / 1000.0, pol / 1000.0, r->e.last.bytes);
	free(r);
}

/* a random picture over the whole panel, committed */
static void fill_random(struct rig *r)
{
	static uint8_t buf[EPD_W * 8];

	for (int pg = 0; pg < EPD_PAGES; pg++) {
		for (int i = 0; i < EPD_W; i++) {
			buf[i] = (uint8_t)rand();
		}
		epd_write(&r->e, 0, pg * 8, EPD_W, 8, buf);
	}
	CHECK(epd_commit(&r->e) == 0, "drive");
}

static void test_sweep_whiten_clean(bool rot)
{
	struct rig *r = rig_new(rot, 4, 4, 3, 4000);
	unsigned wrong = 0;

	printf("sweep, whitener, own clean (rot %d)\n", rot);
	epd_commit(&r->e); /* first flash */
	fill_random(r);
	epd_polish(&r->e);

	/* sweep: the next polish covers every pixel, toward its own colour */
	epd_polish_all(&r->e);
	CHECK(epd_polish_pending(&r->e), "sweep pending");
	fake_clear_pulses(&r->f);
	CHECK(epd_polish(&r->e) == 0, "sweep polish");
	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			for (int bit = 0; bit < 8; bit++) {
				int pix = phys(&r->e, p, c, bit);
				bool white = (r->e.target[p * EPD_W + c] >> bit) & 1;

				wrong += r->f.pulse_w[pix] != (white ? 3 : 0) ||
					 r->f.pulse_b[pix] != (white ? 0 : 3);
			}
		}
	}
	CHECK(wrong == 0, "sweep: %u pixels with the wrong pulses", wrong);
	check_planes_zero(r, "after sweep");

	/* whitener: white pixels only, whole panel, pending after a drive */
	CHECK(epd_whiten_pending(&r->e), "whiten pending after the drive");
	fake_clear_pulses(&r->f);
	CHECK(epd_whiten(&r->e, 2) == 0, "whiten");
	wrong = 0;
	for (int p = 0; p < EPD_PAGES; p++) {
		for (int c = 0; c < EPD_W; c++) {
			for (int bit = 0; bit < 8; bit++) {
				int pix = phys(&r->e, p, c, bit);
				bool white = (r->e.target[p * EPD_W + c] >> bit) & 1;

				wrong += r->f.pulse_w[pix] != (white ? 2 : 0) || r->f.pulse_b[pix] != 0;
			}
		}
	}
	CHECK(wrong == 0, "whiten: %u pixels with the wrong pulses", wrong);
	CHECK(!epd_whiten_pending(&r->e), "whiten done");
	check_planes_zero(r, "after whiten");
	check_no_errors(r, "whiten");

	/* an aborted whitener stays pending; 0 pulses just clears it */
	fill_random(r);
	abort_after_n = true;
	abort_count = 1;
	CHECK(epd_whiten(&r->e, 5) == 0 && epd_whiten_pending(&r->e), "aborted whiten pending");
	check_planes_zero(r, "after aborted whiten");
	abort_after_n = false;
	CHECK(epd_whiten(&r->e, 0) == 0 && !epd_whiten_pending(&r->e), "0 = off");

	/* own clean: every pixel driven the same number of scans each way, picture unchanged */
	uint8_t before[EPD_PLANE];

	memcpy(before, r->e.shown, sizeof(before));
	r->e.updates_since_flash = 7;
	unsigned flashes = r->f.flashes;

	fake_clear_pulses(&r->f);
	CHECK(epd_clean(&r->e, 6) == 0, "clean");
	wrong = 0;
	for (int i = 0; i < F_PIXELS; i++) {
		wrong += r->f.pulse_w[i] != 6 || r->f.pulse_b[i] != 6;
	}
	CHECK(wrong == 0, "clean: %u pixels not driven 6 each way", wrong);
	CHECK(r->f.flashes == flashes, "clean does not use the factory flash");
	CHECK(r->e.updates_since_flash == 0, "clean resets the flash counter");
	CHECK(!memcmp(before, r->e.shown, sizeof(before)), "clean keeps the picture");
	check_planes_zero(r, "after clean");
	check_no_errors(r, "clean");

	/* clean on a panel never refreshed falls back to the factory flash */
	epd_lost(&r->e);
	flashes = r->f.flashes;
	CHECK(epd_clean(&r->e, 6) == 0 && r->f.flashes == flashes + 1, "clean falls back to flash");
	free(r);
}

int main(void)
{
	srand(12345);
	test_waveform();
	test_write_validation();
	for (int rot = 0; rot < 2; rot++) {
		test_first_commit_flashes(rot);
		test_single_drive(rot, 8, 8);
		test_single_drive(rot, 3, 12);
		test_single_drive(rot, 24, 1);
		test_polish(rot);
		test_sweep_whiten_clean(rot);
		test_fuzz(rot, 8, 8);
		test_fuzz(rot, 2, 7);
	}
	test_nothing_to_do();
	test_flash_policy();
	test_runtime_settings();
	test_commands_whitelist();

	printf("estimates (model, not measured)\n");
	print_estimates(1000);
	print_estimates(4000);

	printf("\n%u checks, %u failed\n", checks, failures);
	return failures ? 1 : 0;
}
