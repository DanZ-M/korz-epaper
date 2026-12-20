/* the few LVGL types the icon files need, so the icon code can be tested on a PC */
#pragma once
#include <stdint.h>
#define LV_IMAGE_HEADER_MAGIC 0x19
#define LV_COLOR_FORMAT_I1 7
typedef struct {
	struct {
		uint32_t magic, cf, flags, w, h, stride, reserved_2;
	} header;
	uint32_t data_size;
	const uint8_t *data;
} lv_image_dsc_t;
