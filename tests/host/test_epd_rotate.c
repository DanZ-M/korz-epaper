/* host test: the picture written to epd_write is turned by 0/90/180/270 degrees clockwise */
#include <stdio.h>
#include <string.h>
#include "../../src/epd_fast_core.h"

static int fails, total;
#define CHECK(c) do { total++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static uint8_t pic[EPD_PLANE]; /* [page][column], bit 7 = top row of a page; 1 = white */

static void put(int x, int y, int white)
{
	uint8_t m = (uint8_t)(0x80 >> (y & 7));

	pic[(y / 8) * EPD_W + x] = white ? (uint8_t)(pic[(y / 8) * EPD_W + x] | m) : (uint8_t)(pic[(y / 8) * EPD_W + x] & ~m);
}

static int get(const uint8_t *plane, int x, int y)
{
	return (plane[(y / 8) * EPD_W + x] >> (7 - (y & 7))) & 1;
}

static void noop_cmd(void) {}

int main(void)
{
	static struct epd e;
	struct epd_io io = {0};
	struct epd_cfg cfg = {0};
	int px[3][2] = {{0, 0}, {10, 3}, {199, 150}};

	(void)noop_cmd;
	epd_init(&e, &io, &cfg);
	for (int deg = 0; deg < 360; deg += 90) {
		memset(pic, 0xFF, sizeof(pic));
		for (int i = 0; i < 3; i++) {
			put(px[i][0], px[i][1], 0); /* three black pixels */
		}
		epd_set_rotation(&e, deg);
		CHECK(epd_write(&e, 0, 0, EPD_W, EPD_H, pic) == 0);
		int black = 0;

		for (int y = 0; y < EPD_H; y++) {
			for (int x = 0; x < EPD_W; x++) {
				black += !get(e.target, x, y);
			}
		}
		CHECK(black == 3);
		for (int i = 0; i < 3; i++) {
			int x = px[i][0], y = px[i][1], X, Y;

			if (deg == 0) { X = x; Y = y; }
			else if (deg == 90) { X = EPD_W - 1 - y; Y = x; }
			else if (deg == 180) { X = EPD_W - 1 - x; Y = EPD_H - 1 - y; }
			else { X = y; Y = EPD_H - 1 - x; }
			CHECK(get(e.target, X, Y) == 0);
		}
	}
	/* top left of the picture ends at the top right when turned 90 clockwise */
	memset(pic, 0xFF, sizeof(pic));
	put(0, 0, 0);
	epd_set_rotation(&e, 90);
	epd_write(&e, 0, 0, EPD_W, EPD_H, pic);
	CHECK(get(e.target, 199, 0) == 0);
	/* a window written in pieces gives the same picture as the whole */
	{
		static struct epd e2;
		static uint8_t part[EPD_W * 8];

		epd_init(&e2, &io, &cfg);
		epd_set_rotation(&e2, 270);
		epd_set_rotation(&e, 270);
		epd_write(&e, 0, 0, EPD_W, EPD_H, pic);
		for (int p = 0; p < EPD_PAGES; p++) {
			memcpy(part, &pic[p * EPD_W], EPD_W);
			epd_write(&e2, 0, p * 8, EPD_W, 8, part);
		}
		CHECK(memcmp(e.target, e2.target, EPD_PLANE) == 0);
	}
	epd_set_rotation(&e, -90);
	CHECK(e.rot == 3);
	epd_set_rotation(&e, 360);
	CHECK(e.rot == 0);
	printf("%d checks, %d failed\n", total, fails);
	return fails != 0;
}
