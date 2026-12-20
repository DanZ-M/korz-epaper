#!/bin/sh
# host test of the custom icon slots and the places; needs cc and python3:  sh tests/host/test_epd_icons.sh
set -e
cd "$(dirname "$0")"
T=/tmp/epd_icons_test
rm -rf $T && mkdir -p $T/cfg/widgets $T/none
SRC=../../src
STUB=stub

# the test config: 12x5 white-ink drawing (INVERT 0), 8x2 (INVERT 1, see-through arc), moved places
python3 - "$T/cfg" <<'PY'
import sys
def img2cpp(art, ones):            # image2cpp "horizontal 1 bit per pixel": rows padded to a byte, MSB first
    out=[]
    for row in art:
        for b in range(0, len(row), 8):
            v=0
            for k in range(8):
                ch=row[b+k] if b+k < len(row) else '.'
                v=(v<<1)|(1 if ch==ones else 0)
            out.append('0x%02x'%v)
    return ', '.join(out)
a=['############','#..........#','#....##....#','#..........#','############']   # black ink '#'
b=['#.#.#.#.','.#.#.#.#']
cfg='''#define EPD_ICONS_CUSTOM 1
#define EPD_ICON_CAL_SEARCH_W 12
#define EPD_ICON_CAL_SEARCH_H 5
#define EPD_ICON_ARC_3_CUSTOM 1
#define EPD_ICON_ARC_3_W 8
#define EPD_ICON_ARC_3_H 2
#define EPD_ICON_ARC_3_INVERT 1
#define EPD_ICON_ARC_3_DATA \\
	%s
#define EPD_CAL_X 100
#define EPD_CAL_Y 120
#define EPD_TEMP_Y 60
''' % img2cpp(b,'#')
open(sys.argv[1]+'/epd_icons_config.h','w').write(cfg)
# CAL_SEARCH: plain image2cpp output, one row per line, no backslashes, in widgets/cal_search.inc (switches itself on)
a_bytes=img2cpp(a,'.').split(', ')
open(sys.argv[1]+'/widgets/cal_search.inc','w').write(',\n'.join(', '.join(a_bytes[i:i+2]) for i in range(0,len(a_bytes),2))+'\n')
PY

# 1. custom icons decode to the drawn pictures, the others stay built-in
cat > $T/main.c <<'C'
#include <stdio.h>
#include <string.h>
#include "epd_icons.h"
#include "epd_layout.h"
#define S(x) #x
#define XS(x) S(x)
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL: %s\n", #c); } } while (0)
static void art(const lv_image_dsc_t *d, char *out)
{
	const uint8_t *pal = d->data, *map = d->data + 8;
	int n = 0;
	for (uint32_t y = 0; y < d->header.h; y++) {
		for (uint32_t x = 0; x < d->header.w; x++) {
			int bit = (map[y * d->header.stride + x / 8] >> (7 - x % 8)) & 1;
			const uint8_t *c = pal + 4 * bit;
			out[n++] = c[3] == 0 ? '_' : (c[0] == 0 ? '#' : '.');
		}
		out[n++] = '/';
	}
	out[n] = 0;
}
int main(void)
{
	char s[256];
	art(&EPD_ICON_CAL_SEARCH_IMG, s);
	CHECK(!strcmp(s, "############/#..........#/#....##....#/#..........#/############/"));
	CHECK(EPD_ICON_CAL_SEARCH_IMG.header.w == 12 && EPD_ICON_CAL_SEARCH_IMG.header.h == 5);
	CHECK(EPD_ICON_CAL_SEARCH_IMG.header.stride == 2);
	art(&EPD_ICON_ARC_3_IMG, s);
	CHECK(!strcmp(s, "#_#_#_#_/_#_#_#_#/"));
	CHECK(!strcmp(XS(EPD_ICON_CAL_READY_IMG), "epd_cal_ready"));
	CHECK(!strcmp(XS(EPD_ICON_ARC_4_IMG), "epd_arc_4"));
	CHECK(!strcmp(XS(EPD_ICON_CAL_SEARCH_IMG), "epd_c_cal_search"));
	CHECK(EPD_CAL_X == 100 && EPD_CAL_Y == 120 && EPD_TEMP_Y == 60);
	CHECK(EPD_TEMP_X == 8 && EPD_OUTPUT_X == 8);
	printf("icons: %s\n", fails ? "FAILED" : "ok");
	return fails != 0;
}
C
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/cfg -I$STUB -I$SRC -c -o $T/icons1.o $SRC/epd_icons.c
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/cfg -I$STUB -I$SRC -c -o $T/main.o $T/main.c
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/cfg -I$STUB -I$SRC -c -o $T/custom1.o $SRC/epd_icons_custom.c
cc -o $T/t1 $T/main.o $T/icons1.o $T/custom1.o
$T/t1

# 2. without a config file nothing changes: the old places, no custom code
cat > $T/main2.c <<'C'
#include <stdio.h>
#include "epd_icons.h"
#include "epd_layout.h"
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL: %s\n", #c); } } while (0)
int main(void)
{
	CHECK(EPD_OUTPUT_X == 8 && EPD_OUTPUT_Y == 8 && EPD_PROFILE_X == 56 && EPD_PROFILE_Y == 14);
	CHECK(EPD_BATTERY_X == 172 && EPD_BATTERY_Y == 8);          /* was: top right, 8 px in, 20 px wide */
	CHECK(EPD_SPHERE_X == 53 && EPD_SPHERE_Y == 68);            /* was: centre 100,104 */
	CHECK(EPD_ARC_X == 42 && EPD_ARC_Y == 48);
	CHECK(EPD_HALF_L_X == 6 && EPD_HALF_L_Y == 157 && EPD_HALF_R_X == 146 && EPD_HALF_R_Y == 157);
	CHECK(EPD_CAL_X == 78 && EPD_CAL_Y == 157);                 /* was: top middle of a 44 px icon */
	CHECK(EPD_TEMP_X == 8 && EPD_TEMP_Y == 48);
	CHECK(EPD_ICONS_CUSTOM == 0);
	printf("defaults: %s\n", fails ? "FAILED" : "ok");
	return fails != 0;
}
C
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/none -I$STUB -I$SRC -c -o $T/main2.o $T/main2.c
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/none -I$STUB -I$SRC -c -o $T/icons2.o $SRC/epd_icons.c
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/none -I$STUB -I$SRC -c -o $T/custom2.o $SRC/epd_icons_custom.c
cc -o $T/t2 $T/main2.o $T/icons2.o $T/custom2.o && $T/t2
[ -z "$(nm $T/custom2.o | grep ' [TDR] ')" ] || { echo "FAIL: custom code made without a config"; exit 1; }

# 3. the template as shipped changes nothing
cp ../../epd_icons_config.h $T/none/epd_icons_config.h
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/none -I$STUB -I$SRC -c -o $T/main3.o $T/main2.c
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/none -I$STUB -I$SRC -c -o $T/custom3.o $SRC/epd_icons_custom.c
[ -z "$(nm $T/custom3.o | grep ' [TDR] ')" ] || { echo "FAIL: the template makes custom code"; exit 1; }
echo "template: ok"

# 4. mistakes stop the build with a clear message
mkdir -p $T/bad1 $T/bad2 $T/bad3
python3 - $T <<'PY'
import sys,re
t=sys.argv[1]; s=open(t+'/cfg/epd_icons_config.h').read()
# one byte too many in widgets/cal_search.inc
import os
os.makedirs(t+'/bad1/widgets',exist_ok=True)
open(t+'/bad1/epd_icons_config.h','w').write(s)
open(t+'/bad1/widgets/cal_search.inc','w').write('0x00,\n'+open(t+'/cfg/widgets/cal_search.inc').read())
# bytes in both places
os.makedirs(t+'/bad3/widgets',exist_ok=True)
open(t+'/bad3/epd_icons_config.h','w').write(s+'#define EPD_ICON_CAL_SEARCH_DATA 0x00\n')
open(t+'/bad3/widgets/cal_search.inc','w').write('0x00\n')
# custom on, bytes missing
open(t+'/bad2/epd_icons_config.h','w').write('#define EPD_ICONS_CUSTOM 1\n#define EPD_ICON_CAL_READY_CUSTOM 1\n')
PY
if cc -std=gnu11 -I$T/bad1 -I$STUB -I$SRC -c -o /dev/null $SRC/epd_icons_custom.c 2>$T/e1; then echo "FAIL: wrong length accepted"; exit 1; fi
grep -q "do not fit W x H" $T/e1 || { echo "FAIL: no clear message for a wrong length"; cat $T/e1; exit 1; }
if cc -std=gnu11 -I$T/bad2 -I$STUB -I$SRC -c -o /dev/null $SRC/epd_icons_custom.c 2>$T/e2; then echo "FAIL: missing data accepted"; exit 1; fi
grep -q "EPD_ICON_CAL_READY_DATA" $T/e2 || { echo "FAIL: no clear message for missing data"; cat $T/e2; exit 1; }
echo "mistakes caught: ok"
if cc -std=gnu11 -I$T/bad3 -I$STUB -I$SRC -c -o /dev/null $SRC/epd_icons_custom.c 2>$T/e3; then echo "FAIL: bytes in two places accepted"; exit 1; fi
grep -q "keep only one" $T/e3 || { echo "FAIL: no clear message for bytes in two places"; cat $T/e3; exit 1; }
echo "two places caught: ok"
# a .inc file next to the config but with the master switch off changes nothing
mkdir -p $T/off/widgets && cp $T/cfg/widgets/cal_search.inc $T/off/widgets/ && echo '#define EPD_ICONS_CUSTOM 0' > $T/off/epd_icons_config.h
cc -std=gnu11 -Wall -Wextra -Werror -O1 -I$T/off -I$STUB -I$SRC -c -o $T/custom4.o $SRC/epd_icons_custom.c
[ -z "$(nm $T/custom4.o | grep ' [TDR] ')" ] || { echo "FAIL: master switch off still made custom code"; exit 1; }
echo "master off: ok"
