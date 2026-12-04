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

#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include "../src/epd_fast_core.h"

LOG_MODULE_REGISTER(korz_ssd1681, CONFIG_DISPLAY_LOG_LEVEL);

#define RESET_MS 10

struct fast_config {
	const struct device *mipi_dev;
	struct mipi_dbi_config dbi_config;
	struct gpio_dt_spec busy_gpio;
	uint16_t rotation;
	uint8_t tssv;
};

struct fast_data {
	struct epd epd;
	struct k_mutex lock;
	struct k_work_delayable idle_work;
	const struct device *dev;
	atomic_t busy_flag; /* a new write arrived: the idle pass should give way */
	bool blanked;       /* between blanking_on and blanking_off */
	bool pending;       /* something was written since the last commit */
	bool failed;
};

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
	int err = busy_wait(dev, 5000);

	if (!err) {
		err = mipi_dbi_command_write(cfg->mipi_dev, &cfg->dbi_config, cmd, data, len);
		mipi_dbi_release(cfg->mipi_dev, &cfg->dbi_config);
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

/* send what changed; caller holds the lock */
static void commit(const struct device *dev)
{
	struct fast_data *d = dev->data;
	int err;

	if (!d->pending) {
		return;
	}
	d->pending = false;
	atomic_set(&d->busy_flag, 0);

	if (!d->epd.panel_known || epd_flash_due(&d->epd, CONFIG_KORZ_EPD_FAST_FLASH_AFTER)) {
		err = epd_flash(&d->epd);
		if (err) {
			note_failure(d, err, "full refresh");
			return;
		}
		LOG_INF("epd flash %u ms", d->epd.last.ms);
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
	}
	k_work_reschedule(&d->idle_work, K_MSEC(CONFIG_KORZ_EPD_FAST_POLISH_DELAY_MS));
}

static void idle_fn(struct k_work *work)
{
	struct k_work_delayable *dw = k_work_delayable_from_work(work);
	struct fast_data *d = CONTAINER_OF(dw, struct fast_data, idle_work);
	int err = 0;

	k_mutex_lock(&d->lock, K_FOREVER);
	if (epd_polish_pending(&d->epd)) {
		atomic_set(&d->busy_flag, 0);
		err = epd_polish(&d->epd);
		if (!err) {
			LOG_INF("epd polish %u scans, %u ms", d->epd.last.scans, d->epd.last.ms);
		}
	}
	if (!err && !epd_polish_pending(&d->epd)) {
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
		.black_pulses = CONFIG_KORZ_EPD_FAST_BLACK_PULSES,
		.white_pulses = CONFIG_KORZ_EPD_FAST_WHITE_PULSES,
		.polish_pulses = CONFIG_KORZ_EPD_FAST_POLISH_PULSES,
		.frame_rate = CONFIG_KORZ_EPD_FAST_FRAME_RATE,
		.border_fast = CONFIG_KORZ_EPD_FAST_BORDER,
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
	k_mutex_init(&d->lock);
	k_work_init_delayable(&d->idle_work, idle_fn);
	epd_init(&d->epd, &io, &ec);
	epd_lost(&d->epd); /* the first update is a full refresh */

	err = mipi_dbi_reset(cfg->mipi_dev, RESET_MS);
	if (err) {
		return err;
	}
	k_msleep(RESET_MS);
	LOG_INF("fast SSD1681: black %d white %d polish %d, flash after %d updates, SPI max %u Hz",
		ec.black_pulses, ec.white_pulses, ec.polish_pulses,
		CONFIG_KORZ_EPD_FAST_FLASH_AFTER, (unsigned int)cfg->dbi_config.config.frequency);
	return 0;
}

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
