#!/bin/sh
# host test: the module's values come from config/epd_tune_config.h or the defaults; mistakes stop the build
set -e
cd "$(dirname "$0")"
T=/tmp/epd_values_test; rm -rf $T && mkdir -p $T/none $T/set $T/bad
SRC=../../src
cat > $T/m.c <<'C'
#include <stdio.h>
#include "epd_defaults.h"
int main(void)
{
	printf("%d %d %d %d\n", EPD_FULL_IDLE_S, EPD_FULL_AFTER_CHANGES, EPD_SIDES_POLL_MS, EPD_ICON_CAL_BLINK_MS);
	return 0;
}
C
cc -std=gnu11 -Wall -Wextra -Werror -I$T/none -I$SRC -o $T/a $T/m.c && [ "$($T/a)" = "20 12 500 0" ] || { echo "FAIL: defaults"; exit 1; }
printf '#define EPD_FULL_IDLE_S 45\n#define EPD_FULL_AFTER_CHANGES 0\n#define EPD_SIDES_POLL_MS 250\n#define EPD_ICON_CAL_BLINK_MS 2000\n' > $T/set/epd_tune_config.h
cc -std=gnu11 -Wall -Wextra -Werror -I$T/set -I$SRC -o $T/b $T/m.c && [ "$($T/b)" = "45 0 250 2000" ] || { echo "FAIL: config values"; exit 1; }
for v in "EPD_FULL_IDLE_S 0" "EPD_FULL_AFTER_CHANGES 5000" "EPD_SIDES_POLL_MS 10" "EPD_ICON_CAL_BLINK_MS 100" "EPD_ICON_CAL_BLINK_MS 20000"; do
	echo "#define $v" > $T/bad/epd_tune_config.h
	if cc -std=gnu11 -I$T/bad -I$SRC -o /dev/null $T/m.c 2>$T/e; then echo "FAIL: $v accepted"; exit 1; fi
	grep -q "must be" $T/e || { echo "FAIL: no clear message for $v"; exit 1; }
done
echo "values: ok"
