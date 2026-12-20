#!/bin/sh
# Host test of the fast e-paper drive: needs only a C compiler.
#   sh tests/host/run.sh
set -e
cd "$(dirname "$0")"
cc -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
	-o /tmp/test_epd_fast test_epd_fast.c fake_ssd1681.c ../../src/epd_fast_core.c
/tmp/test_epd_fast
cc -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
	-o /tmp/test_epd_rotate test_epd_rotate.c ../../src/epd_fast_core.c
/tmp/test_epd_rotate
cc -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
	-o /tmp/test_epd_temp test_epd_temp.c
/tmp/test_epd_temp
sh ./test_epd_icons.sh
sh ./test_epd_values.sh
