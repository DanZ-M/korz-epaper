/* host test of the temperature text rule: sh tests/host/run.sh */
#include <stdio.h>
#include <string.h>
#include "../../src/epd_temp_core.h"

static int fails, checks;
#define CHECK(c)                                                                             \
	do {                                                                                 \
		checks++;                                                                    \
		if (!(c)) {                                                                  \
			fails++;                                                             \
			printf("FAIL line %d: %s\n", __LINE__, #c);                          \
		}                                                                            \
	} while (0)

int main(void)
{
	struct epd_temp t = {0};
	char s[16] = "";

	/* text */
	epd_temp_text(31400, s, sizeof(s));
	CHECK(!strcmp(s, "31.4\xc2\xb0" "C"));
	epd_temp_text(5000, s, sizeof(s));
	CHECK(!strcmp(s, "5.0\xc2\xb0" "C"));
	epd_temp_text(-3200, s, sizeof(s));
	CHECK(!strcmp(s, "-3.2\xc2\xb0" "C"));
	epd_temp_text(0, s, sizeof(s));
	CHECK(!strcmp(s, "0.0\xc2\xb0" "C"));
	CHECK(epd_temp_round100(31449) == 31400);
	CHECK(epd_temp_round100(31450) == 31500);
	CHECK(epd_temp_round100(-31450) == -31500);

	/* the first reading draws at once */
	CHECK(epd_temp_feed(&t, 31388, 12, 200, 0, s, sizeof(s)));
	CHECK(!strcmp(s, "31.4\xc2\xb0" "C"));

	/* noise of +-0.1 C: 100 windows, never a redraw */
	int redraws = 0;
	for (int i = 0; i < 1200; i++) {
		int32_t mc = 31388 + ((i * 7) % 3 - 1) * 100;

		redraws += epd_temp_feed(&t, mc, 12, 200, 0, s, sizeof(s));
	}
	CHECK(redraws == 0);

	/* a real rise of 0.3 C is drawn once, when the window ends */
	int when = -1;
	for (int i = 0; i < 24; i++) {
		if (epd_temp_feed(&t, 31700, 12, 200, 0, s, sizeof(s)) && when < 0) {
			when = i;
		}
	}
	CHECK(when == 11);
	CHECK(!strcmp(s, "31.7\xc2\xb0" "C"));

	/* a step of exactly 0.2 C counts */
	struct epd_temp u = {0};
	CHECK(epd_temp_feed(&u, 30000, 1, 200, 0, s, sizeof(s)));
	CHECK(!epd_temp_feed(&u, 30100, 1, 200, 0, s, sizeof(s)));
	CHECK(epd_temp_feed(&u, 30200, 1, 200, 0, s, sizeof(s)));

	/* offset */
	struct epd_temp v = {0};
	CHECK(epd_temp_feed(&v, 31400, 1, 200, -4000, s, sizeof(s)));
	CHECK(!strcmp(s, "27.4\xc2\xb0" "C"));

	/* sensor gap: text stays */
	printf("%d checks, %d failed\n", checks, fails);
	return fails != 0;
}
