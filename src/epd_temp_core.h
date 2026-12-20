/* korz-epaper: the temperature text: averaging and the rule for when to redraw. Plain C, no Zephyr
 * (host test: tests/host/test_epd_temp.c). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct epd_temp {
	int32_t sum;     /* milli-degrees added up in this window */
	int n;           /* readings in this window */
	int32_t shown;   /* what the text says now, milli-degrees (a multiple of 100) */
	bool have;       /* the text has been drawn at least once */
};

/* "31.4" + degree sign + "C" (UTF-8); a minus sign below zero. 7 characters at most, plus the end. */
static inline void epd_temp_text(int32_t tenths_mc, char *out, size_t n)
{
	int32_t t = tenths_mc / 100; /* tenths of a degree */
	const char *sign = t < 0 ? "-" : "";

	if (t < 0) {
		t = -t;
	}
	snprintf(out, n, "%s%d.%d\xc2\xb0" "C", sign, (int)(t / 10), (int)(t % 10));
}

static inline int32_t epd_temp_round100(int32_t mc)
{
	return (mc >= 0 ? mc + 50 : mc - 50) / 100 * 100;
}

/* One reading (chip temperature in milli-degrees). Returns true when `text` holds a new text to draw:
 * the first reading at once, then once per `average` readings, and only if the average moved by at least
 * `step_mc` from what is shown. */
static inline bool epd_temp_feed(struct epd_temp *t, int32_t mc, int average, int32_t step_mc,
				 int32_t offset_mc, char *text, size_t n)
{
	int32_t avg;

	t->sum += mc + offset_mc;
	t->n++;
	if (t->have && t->n < average) {
		return false;
	}
	avg = epd_temp_round100(t->sum / t->n);
	t->sum = 0;
	t->n = 0;
	if (t->have) {
		int32_t d = avg - t->shown;

		if ((d < 0 ? -d : d) < step_mc) {
			return false;
		}
	}
	t->shown = avg;
	t->have = true;
	epd_temp_text(avg, text, n);
	return true;
}
