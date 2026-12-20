/*
 * korz-epaper: fast SSD1681 display driver (replaces Zephyr's ssd16xx for this one controller).
 *
 * Same devicetree node as the stock driver (compatible "solomon,ssd1681" under a mipi-dbi parent),
 * so the overlay does not change; set CONFIG_SSD16XX=n and CONFIG_KORZ_EPD_FAST=y.
 *
 * What the display API does here:
 *   write()         copies the picture into the engine (src/epd_fast_core.c); nothing is sent yet
 *   blanking_off()  LVGL has finished a frame: send what changed (one batch)
 *   blanking_on()   LVGL is about to flush several pieces: wait for them
 * The work after a batch (clean-up pass, analog power off, periodic full refresh) runs from a
 * delayed work item once the screen has been quiet.
 */
#define DT_DRV_COMPAT solomon_ssd1681

#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include "../src/epd_fast_core.h"
#include "../src/epd_defaults.h" /* also reads config/epd_tune_config.h */

#include <korz/epd_tune.h>
#if EPD_TUNE_ENABLE
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/korz/epd_tune.h>
#endif

LOG_MODULE_REGISTER(korz_ssd1681, CONFIG_DISPLAY_LOG_LEVEL);

#define RESET_MS 10

struct fast_config {
	const struct device *mipi_dev;
	struct mipi_dbi_config dbi_config;
	struct gpio_dt_spec busy_gpio;
	uint16_t rotation;
	uint8_t tssv;
};

/* same order and numbers as EPDT_* in dt-bindings/korz/epd_tune.h */
enum {
	T_BLACK, T_WHITE, T_POLISH, T_DELAY, T_FRAME, T_BORDER, T_FLASH, T_SPI,
	T_SWEEP, T_WHITEN, T_CLEAN, T_FMODE, T_COUNT
};

struct fast_data {
	struct epd epd;
	struct mipi_dbi_config dbi; /* a copy: the SPI clock can change while running */
	int32_t tv[T_COUNT];        /* the settings now (RAM only) */
	int32_t boot[T_COUNT];      /* the settings at boot */
	bool tv_dirty;              /* tv changed, apply before the next update */
	struct k_mutex lock;
	struct k_work_delayable idle_work;
	const struct device *dev;
	atomic_t busy_flag; /* a new write arrived: the idle pass should give way */
	bool blanked;       /* between blanking_on and blanking_off */
	bool pending;       /* something was written since the last commit */
	bool failed;
	uint32_t since_sweep; /* fast updates since the last whole-panel polish */
};

static const struct device *g_dev; /* the one display, for the tuning keys */

static int busy_wait(const struct device *dev, uint32_t timeout_ms)
{
	const struct fast_config *cfg = dev->config;
	int64_t end = k_uptime_get() + timeout_ms;

	while (gpio_pin_get_dt(&cfg->busy_gpio) > 0) {
		if (k_uptime_get() > end) {
			return -ETIMEDOUT;
		}
		k_usleep(300);
	}
	return 0;
}

/* engine callbacks */
static int io_cmd(void *ctx, uint8_t cmd, const uint8_t *data, size_t len)
{
	const struct device *dev = ctx;
	const struct fast_config *cfg = dev->config;
	struct fast_data *d = dev->data;
	int err = busy_wait(dev, 5000);

	if (!err) {
		err = mipi_dbi_command_write(cfg->mipi_dev, &d->dbi, cmd, data, len);
		mipi_dbi_release(cfg->mipi_dev, &d->dbi);
	}
	return err;
}

static int io_wait(void *ctx, uint32_t timeout_ms)
{
	return busy_wait(ctx, timeout_ms);
}

static uint32_t io_now(void *ctx)
{
	ARG_UNUSED(ctx);
	return (uint32_t)k_uptime_get();
}

static bool io_abort(void *ctx)
{
	struct fast_data *d = ((const struct device *)ctx)->data;

	return atomic_get(&d->busy_flag) != 0;
}

static void note_failure(struct fast_data *d, int err, const char *what)
{
	LOG_ERR("e-paper %s failed (%d): the next update is a full refresh", what, err);
	epd_lost(&d->epd);
	d->failed = true;
}

/* settings changed from the keyboard take effect here; caller holds the lock */
static void apply_settings(struct fast_data *d)
{
	if (!d->tv_dirty) {
		return;
	}
	d->tv_dirty = false;
	d->epd.cfg.black_pulses = (uint8_t)d->tv[T_BLACK];
	d->epd.cfg.white_pulses = (uint8_t)d->tv[T_WHITE];
	d->epd.cfg.polish_pulses = (uint8_t)d->tv[T_POLISH];
	d->dbi.config.frequency = (uint32_t)d->tv[T_SPI] * 1000U;
	if (d->epd.cfg.frame_rate != (uint8_t)d->tv[T_FRAME] ||
	    d->epd.cfg.border_fast != (uint8_t)d->tv[T_BORDER]) {
		d->epd.cfg.frame_rate = (uint8_t)d->tv[T_FRAME];
		d->epd.cfg.border_fast = (uint8_t)d->tv[T_BORDER];
		epd_power_off(&d->epd);
		epd_reconfigure(&d->epd); /* the waveform and the border are loaded again */
	}
}

/* the periodic (or asked for) full refresh: own clean or the factory flash; caller holds the lock */
static int full_refresh(struct fast_data *d)
{
	int err;
	bool own = d->epd.panel_known && d->tv[T_FMODE] == 1;

	err = own ? epd_clean(&d->epd, (int)d->tv[T_CLEAN]) : epd_flash(&d->epd);
	if (err) {
		note_failure(d, err, own ? "clean" : "full refresh");
		return err;
	}
	d->since_sweep = 0;
	LOG_INF("epd %s %u ms", own ? "clean" : "flash", d->epd.last.ms);
	return 0;
}

/* send what changed; caller holds the lock */
static void commit(const struct device *dev)
{
	struct fast_data *d = dev->data;
	int err;

	apply_settings(d);

	if (!d->pending) {
		return;
	}
	d->pending = false;
	atomic_set(&d->busy_flag, 0);

	if (!d->epd.panel_known || epd_flash_due(&d->epd, (unsigned int)d->tv[T_FLASH])) {
		if (full_refresh(d)) {
			return;
		}
	} else {
		err = epd_commit(&d->epd);
		if (err) {
			note_failure(d, err, "update");
			return;
		}
		LOG_INF("epd drive %u px, box p%d-%d c%d-%d, %u scans, %u bytes, %u ms",
			d->epd.last.pixels, d->epd.last.box.p0, d->epd.last.box.p1,
			d->epd.last.box.c0, d->epd.last.box.c1, d->epd.last.scans,
			d->epd.last.bytes, d->epd.last.ms);
		if (d->tv[T_SWEEP] && ++d->since_sweep >= (uint32_t)d->tv[T_SWEEP]) {
			d->since_sweep = 0;
			epd_polish_all(&d->epd);
		}
	}
	k_work_reschedule(&d->idle_work, K_MSEC(d->tv[T_DELAY]));
}

static void idle_fn(struct k_work *work)
{
	struct k_work_delayable *dw = k_work_delayable_from_work(work);
	struct fast_data *d = CONTAINER_OF(dw, struct fast_data, idle_work);
	int err = 0;

	k_mutex_lock(&d->lock, K_FOREVER);
	apply_settings(d);
	if (epd_polish_pending(&d->epd)) {
		atomic_set(&d->busy_flag, 0);
		err = epd_polish(&d->epd);
		if (!err) {
			LOG_INF("epd polish %u scans, %u ms", d->epd.last.scans, d->epd.last.ms);
		}
	}
	if (!err && !epd_polish_pending(&d->epd) && epd_whiten_pending(&d->epd)) {
		atomic_set(&d->busy_flag, 0);
		err = epd_whiten(&d->epd, (int)d->tv[T_WHITEN]);
		if (!err && d->epd.last.scans) {
			LOG_INF("epd whiten %u scans, %u ms", d->epd.last.scans, d->epd.last.ms);
		}
	}
	if (!err && !epd_polish_pending(&d->epd) && !epd_whiten_pending(&d->epd)) {
		err = epd_power_off(&d->epd);
	}
	if (err) {
		note_failure(d, err, "idle pass");
	}
	k_mutex_unlock(&d->lock);
}

/* display API */
static int fast_write(const struct device *dev, const uint16_t x, const uint16_t y,
		      const struct display_buffer_descriptor *desc, const void *buf)
{
	struct fast_data *d = dev->data;
	const uint8_t *src = buf;
	int err = 0;

	if (desc->width == 0 || desc->height == 0) {
		return -EINVAL;
	}
	if (desc->pitch < desc->width) {
		return -EINVAL;
	}

	atomic_set(&d->busy_flag, 1);
	k_mutex_lock(&d->lock, K_FOREVER);
	if (desc->pitch == desc->width) {
		err = epd_write(&d->epd, x, y, desc->width, desc->height, src);
	} else {
		/* rows of pages with a longer stride: hand them over one page at a time */
		for (uint16_t p = 0; p < desc->height / 8 && !err; p++) {
			err = epd_write(&d->epd, x, y + p * 8, desc->width, 8,
					src + (size_t)p * desc->pitch);
		}
	}
	if (!err) {
		d->pending = true;
		if (!d->blanked) {
			commit(dev);
		}
	}
	k_mutex_unlock(&d->lock);
	return err;
}

static int fast_blanking_on(const struct device *dev)
{
	struct fast_data *d = dev->data;

	d->blanked = true;
	return 0;
}

static int fast_blanking_off(const struct device *dev)
{
	struct fast_data *d = dev->data;

	k_mutex_lock(&d->lock, K_FOREVER);
	d->blanked = false;
	commit(dev);
	k_mutex_unlock(&d->lock);
	return 0;
}

static void fast_caps(const struct device *dev, struct display_capabilities *caps)
{
	ARG_UNUSED(dev);
	memset(caps, 0, sizeof(*caps));
	caps->x_resolution = EPD_W;
	caps->y_resolution = EPD_H;
	caps->supported_pixel_formats = PIXEL_FORMAT_MONO10;
	caps->current_pixel_format = PIXEL_FORMAT_MONO10;
	caps->screen_info = SCREEN_INFO_MONO_VTILED | SCREEN_INFO_MONO_MSB_FIRST | SCREEN_INFO_EPD;
	caps->current_orientation = DISPLAY_ORIENTATION_NORMAL;
}

static int fast_set_pixel_format(const struct device *dev, const enum display_pixel_format pf)
{
	ARG_UNUSED(dev);
	return pf == PIXEL_FORMAT_MONO10 ? 0 : -ENOTSUP;
}

static int fast_set_orientation(const struct device *dev, const enum display_orientation o)
{
	ARG_UNUSED(dev);
	return o == DISPLAY_ORIENTATION_NORMAL ? 0 : -ENOTSUP;
}

static int fast_init(const struct device *dev)
{
	const struct fast_config *cfg = dev->config;
	struct fast_data *d = dev->data;
	struct epd_io io = {io_cmd, io_wait, io_now, io_abort, (void *)dev};
	struct epd_cfg ec = {
		.rotated180 = cfg->rotation == 180,
		.black_pulses = EPD_TUNE_BLACK_DEFAULT,
		.white_pulses = EPD_TUNE_WHITE_DEFAULT,
		.polish_pulses = EPD_TUNE_POLISH_DEFAULT,
		.frame_rate = EPD_TUNE_FRAME_DEFAULT,
		.border_fast = EPD_TUNE_BORDER_DEFAULT,
		.border_full = 0x05,
		.tssv = cfg->tssv,
	};
	int err;

	if (!device_is_ready(cfg->mipi_dev) || !gpio_is_ready_dt(&cfg->busy_gpio)) {
		return -ENODEV;
	}
	err = gpio_pin_configure_dt(&cfg->busy_gpio, GPIO_INPUT);
	if (err) {
		return err;
	}
	if (cfg->rotation != 0 && cfg->rotation != 180) {
		LOG_ERR("rotation %u is not supported by the fast driver", cfg->rotation);
		return -EINVAL;
	}

	d->dev = dev;
	d->dbi = cfg->dbi_config;
	d->boot[T_BLACK] = EPD_TUNE_BLACK_DEFAULT;
	d->boot[T_WHITE] = EPD_TUNE_WHITE_DEFAULT;
	d->boot[T_POLISH] = EPD_TUNE_POLISH_DEFAULT;
	d->boot[T_DELAY] = EPD_TUNE_DELAY_DEFAULT;
	d->boot[T_FRAME] = EPD_TUNE_FRAME_DEFAULT;
	d->boot[T_BORDER] = EPD_TUNE_BORDER_DEFAULT;
	d->boot[T_FLASH] = EPD_TUNE_FLASH_DEFAULT;
	d->boot[T_SPI] = (int32_t)(cfg->dbi_config.config.frequency / 1000U);
	d->boot[T_SWEEP] = EPD_TUNE_SWEEP_DEFAULT;
	d->boot[T_WHITEN] = EPD_TUNE_WHITEN_DEFAULT;
	d->boot[T_CLEAN] = EPD_TUNE_CLEAN_DEFAULT;
	d->boot[T_FMODE] = EPD_TUNE_FMODE_DEFAULT;
	memcpy(d->tv, d->boot, sizeof(d->tv));
	g_dev = dev;
	k_mutex_init(&d->lock);
	k_work_init_delayable(&d->idle_work, idle_fn);
	epd_init(&d->epd, &io, &ec);
	epd_lost(&d->epd); /* the first update is a full refresh */

	err = mipi_dbi_reset(cfg->mipi_dev, RESET_MS);
	if (err) {
		return err;
	}
	k_msleep(RESET_MS);
	LOG_INF("fast SSD1681: black %d white %d polish %d, flash after %d updates (mode %d), "
		"sweep %d, whiten %d, SPI max %u Hz",
		ec.black_pulses, ec.white_pulses, ec.polish_pulses, EPD_TUNE_FLASH_DEFAULT,
		EPD_TUNE_FMODE_DEFAULT, EPD_TUNE_SWEEP_DEFAULT, EPD_TUNE_WHITEN_DEFAULT,
		(unsigned int)cfg->dbi_config.config.frequency);
	/* the settings in the log of every update are the live ones, see epd_tune_config.h */
	return 0;
}


#if EPD_TUNE_ENABLE
/* ---------------------------------------------------------------------------------------------
 * Tuning from the keyboard (&epdt, see epd_tune_config.h for the limits and what each one does)
 * ------------------------------------------------------------------------------------------- */

#ifndef EPD_TUNE_BLACK_MIN
#define EPD_TUNE_BLACK_MIN 1
#define EPD_TUNE_BLACK_MAX 60
#define EPD_TUNE_BLACK_STEP 1
#endif
#ifndef EPD_TUNE_WHITE_MIN
#define EPD_TUNE_WHITE_MIN 1
#define EPD_TUNE_WHITE_MAX 60
#define EPD_TUNE_WHITE_STEP 1
#endif
#ifndef EPD_TUNE_POLISH_MIN
#define EPD_TUNE_POLISH_MIN 0
#define EPD_TUNE_POLISH_MAX 40
#define EPD_TUNE_POLISH_STEP 1
#endif
#ifndef EPD_TUNE_DELAY_MIN
#define EPD_TUNE_DELAY_MIN 50
#define EPD_TUNE_DELAY_MAX 5000
#define EPD_TUNE_DELAY_STEP 50
#endif
#ifndef EPD_TUNE_FRAME_MIN
#define EPD_TUNE_FRAME_MIN 0
#define EPD_TUNE_FRAME_MAX 7
#define EPD_TUNE_FRAME_STEP 1
#endif
#ifndef EPD_TUNE_FLASH_MIN
#define EPD_TUNE_FLASH_MIN 0
#define EPD_TUNE_FLASH_MAX 1000
#define EPD_TUNE_FLASH_STEP 10
#endif
#ifndef EPD_TUNE_SWEEP_MIN
#define EPD_TUNE_SWEEP_MIN 0
#define EPD_TUNE_SWEEP_MAX 200
#define EPD_TUNE_SWEEP_STEP 1
#endif
#ifndef EPD_TUNE_WHITEN_MIN
#define EPD_TUNE_WHITEN_MIN 0
#define EPD_TUNE_WHITEN_MAX 40
#define EPD_TUNE_WHITEN_STEP 1
#endif
#ifndef EPD_TUNE_CLEAN_MIN
#define EPD_TUNE_CLEAN_MIN 1
#define EPD_TUNE_CLEAN_MAX 60
#define EPD_TUNE_CLEAN_STEP 1
#endif
#ifndef EPD_TUNE_BORDER_LIST
#define EPD_TUNE_BORDER_LIST 0x00, 0x01, 0x02, 0x03, 0x05, 0x3C, 0x40, 0x70, 0x80, 0xC0
#endif
#ifndef EPD_TUNE_SPI_LIST_KHZ
#define EPD_TUNE_SPI_LIST_KHZ 1000, 2000, 4000, 8000, 10000, 16000, 20000, 24000, 32000
#endif

static const int32_t border_list[] = {EPD_TUNE_BORDER_LIST};
static const int32_t spi_list[] = {EPD_TUNE_SPI_LIST_KHZ};

struct tunable {
	char tag; /* the letter in the typed report */
	const char *name;
	int32_t min, max, step;
	const int32_t *list; /* non-NULL: steps through the list (ascending), min/max unused */
	uint8_t n;
};

static const struct tunable tun[T_COUNT] = {
	[T_BLACK] = {'b', "black pulses", EPD_TUNE_BLACK_MIN, EPD_TUNE_BLACK_MAX, EPD_TUNE_BLACK_STEP},
	[T_WHITE] = {'w', "white pulses", EPD_TUNE_WHITE_MIN, EPD_TUNE_WHITE_MAX, EPD_TUNE_WHITE_STEP},
	[T_POLISH] = {'p', "polish pulses", EPD_TUNE_POLISH_MIN, EPD_TUNE_POLISH_MAX,
		      EPD_TUNE_POLISH_STEP},
	[T_DELAY] = {'d', "polish delay ms", EPD_TUNE_DELAY_MIN, EPD_TUNE_DELAY_MAX,
		     EPD_TUNE_DELAY_STEP},
	[T_FRAME] = {'f', "frame rate", EPD_TUNE_FRAME_MIN, EPD_TUNE_FRAME_MAX, EPD_TUNE_FRAME_STEP},
	[T_BORDER] = {'r', "border", 0, 0, 0, border_list, ARRAY_SIZE(border_list)},
	[T_FLASH] = {'n', "flash after", EPD_TUNE_FLASH_MIN, EPD_TUNE_FLASH_MAX, EPD_TUNE_FLASH_STEP},
	[T_SPI] = {'s', "spi kHz", 0, 0, 0, spi_list, ARRAY_SIZE(spi_list)},
	[T_SWEEP] = {'e', "sweep every", EPD_TUNE_SWEEP_MIN, EPD_TUNE_SWEEP_MAX, EPD_TUNE_SWEEP_STEP},
	[T_WHITEN] = {'h', "whiten pulses", EPD_TUNE_WHITEN_MIN, EPD_TUNE_WHITEN_MAX,
		      EPD_TUNE_WHITEN_STEP},
	[T_CLEAN] = {'c', "clean pulses", EPD_TUNE_CLEAN_MIN, EPD_TUNE_CLEAN_MAX, EPD_TUNE_CLEAN_STEP},
	[T_FMODE] = {'m', "flash mode (0 factory, 1 own clean)", 0, 1, 1},
};

static int32_t step_value(const struct tunable *t, int32_t cur, bool up)
{
	if (t->list) {
		if (up) {
			for (int i = 0; i < t->n; i++) {
				if (t->list[i] > cur) {
					return t->list[i];
				}
			}
			return t->list[t->n - 1];
		}
		for (int i = t->n - 1; i >= 0; i--) {
			if (t->list[i] < cur) {
				return t->list[i];
			}
		}
		return t->list[0];
	}
	int32_t v = cur + (up ? t->step : -t->step);

	return CLAMP(v, t->min, t->max);
}

/* typing the settings into the computer: lowercase letters, digits and spaces only */
static uint32_t type_keys[80];
static uint8_t type_n, type_i;
static bool type_down;

static void type_fn(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(type_work, type_fn);

static void type_fn(struct k_work *work)
{
	if (type_i >= type_n) {
		type_n = 0;
		return;
	}
	raise_zmk_keycode_state_changed_from_encoded(type_keys[type_i], !type_down, k_uptime_get());
	if (type_down) {
		type_i++;
	}
	type_down = !type_down;
	k_work_reschedule(&type_work, K_MSEC(10));
}

static void type_text(const char *s)
{
	type_n = type_i = 0;
	type_down = false;
	for (; *s && type_n < ARRAY_SIZE(type_keys); s++) {
		uint32_t id;

		if (*s >= 'a' && *s <= 'z') {
			id = HID_USAGE_KEY_KEYBOARD_A + (*s - 'a');
		} else if (*s >= '1' && *s <= '9') {
			id = HID_USAGE_KEY_KEYBOARD_1_AND_EXCLAMATION + (*s - '1');
		} else if (*s == '0') {
			id = HID_USAGE_KEY_KEYBOARD_0_AND_RIGHT_PARENTHESIS;
		} else if (*s == ' ') {
			id = HID_USAGE_KEY_KEYBOARD_SPACEBAR;
		} else {
			continue;
		}
		type_keys[type_n++] = ZMK_HID_USAGE(HID_USAGE_KEY, id);
	}
	k_work_reschedule(&type_work, K_NO_WAIT);
}

static atomic_t job; /* 0 none, else EPDT_TYPE / EPDT_TEST / EPDT_FLASH_NOW */

static void job_fn(struct k_work *work)
{
	const struct device *dev = g_dev;
	struct fast_data *d = dev->data;
	int what = (int)atomic_set(&job, 0);

	if (what == EPDT_TYPE) {
		char text[96];
		int n = 0;

		for (int i = 0; i < T_COUNT; i++) {
			n += snprintf(text + n, sizeof(text) - n, "%s%c%d", i ? " " : "", tun[i].tag,
				      (int)d->tv[i]);
		}
		LOG_INF("epdt: %s", text);
		type_text(text);
	} else if (what == EPDT_TEST) {
		k_mutex_lock(&d->lock, K_FOREVER);
		for (int pass = 0; pass < 2; pass++) {
			epd_invert(&d->epd);
			d->pending = true;
			commit(dev);
		}
		k_mutex_unlock(&d->lock);
	} else if (what == EPDT_FLASH_NOW) {
		k_mutex_lock(&d->lock, K_FOREVER);
		commit(dev); /* bring anything waiting onto the panel first */
		apply_settings(d);
		if (!full_refresh(d)) {
			epd_power_off(&d->epd);
		}
		k_mutex_unlock(&d->lock);
	}
}

static K_WORK_DEFINE(job_work, job_fn);

int korz_epd_tune(uint8_t what, uint8_t action)
{
	struct fast_data *d = g_dev ? g_dev->data : NULL;

	if (!d) {
		return -ENODEV;
	}
	if (what == EPDT_ALL) {
		if (action == EPDT_DEFAULT) {
			memcpy(d->tv, d->boot, sizeof(d->tv));
			d->tv_dirty = true;
			LOG_INF("epdt: all settings back to the boot values");
		} else if (action == EPDT_TYPE || action == EPDT_TEST || action == EPDT_FLASH_NOW) {
			atomic_set(&job, action);
			k_work_submit(&job_work);
		} else {
			return -EINVAL;
		}
		return 0;
	}
	if (what >= T_COUNT) {
		return -EINVAL;
	}
	const struct tunable *t = &tun[what];
	int32_t v = d->tv[what];

	switch (action) {
	case EPDT_UP:
	case EPDT_DOWN:
		v = step_value(t, v, action == EPDT_UP);
		break;
	case EPDT_DEFAULT:
		v = d->boot[what];
		break;
	default:
		return -EINVAL;
	}
	d->tv[what] = v;
	d->tv_dirty = true;
	if (t->list) {
		LOG_INF("epdt: %s = %d (list %d..%d)", t->name, (int)v, (int)t->list[0],
			(int)t->list[t->n - 1]);
	} else {
		LOG_INF("epdt: %s = %d (%d..%d), used from the next update", t->name, (int)v,
			(int)t->min, (int)t->max);
	}
	return 0;
}
#else  /* EPD_TUNE_ENABLE 0: the driver runs on the defaults, &epdt does nothing */
int korz_epd_tune(uint8_t what, uint8_t action)
{
	ARG_UNUSED(what);
	ARG_UNUSED(action);
	return -ENOTSUP;
}
#endif /* EPD_TUNE_ENABLE */

static DEVICE_API(display, fast_api) = {
	.blanking_on = fast_blanking_on,
	.blanking_off = fast_blanking_off,
	.write = fast_write,
	.get_capabilities = fast_caps,
	.set_pixel_format = fast_set_pixel_format,
	.set_orientation = fast_set_orientation,
};

#define FAST_DEFINE(n)                                                                       \
	static const struct fast_config fast_cfg_##n = {                                     \
		.mipi_dev = DEVICE_DT_GET(DT_PARENT(DT_DRV_INST(n))),                        \
		.dbi_config = {                                                              \
			.mode = MIPI_DBI_MODE_SPI_4WIRE,                                     \
			.config = MIPI_DBI_SPI_CONFIG_DT(DT_DRV_INST(n),                     \
				SPI_OP_MODE_MASTER | SPI_WORD_SET(8) | SPI_HOLD_ON_CS |      \
				SPI_LOCK_ON, 0),                                             \
		},                                                                           \
		.busy_gpio = GPIO_DT_SPEC_INST_GET(n, busy_gpios),                           \
		.rotation = DT_INST_PROP_OR(n, rotation, 0),                                       \
		.tssv = DT_INST_PROP_OR(n, tssv, 0),                                         \
	};                                                                                   \
	static struct fast_data fast_data_##n;                                               \
	DEVICE_DT_INST_DEFINE(n, fast_init, NULL, &fast_data_##n, &fast_cfg_##n, POST_KERNEL, \
			      CONFIG_DISPLAY_INIT_PRIORITY, &fast_api)

DT_INST_FOREACH_STATUS_OKAY(FAST_DEFINE)

/* Turn the picture (0, 90, 180, 270 degrees clockwise) for what LVGL writes next; the caller redraws
 * the whole screen afterwards (src/epd_orient.c). The mounting set by rotation = <180> in the
 * devicetree stays as it is: this turns the picture on top of it. */
#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
int korz_epd_set_rotation(int degrees)
{
	const struct device *dev = DEVICE_DT_INST_GET(0);
	struct fast_data *d = dev->data;

	if (!device_is_ready(dev)) {
		return -ENODEV;
	}
	k_mutex_lock(&d->lock, K_FOREVER);
	epd_set_rotation(&d->epd, degrees);
	k_mutex_unlock(&d->lock);
	return 0;
}
#endif
