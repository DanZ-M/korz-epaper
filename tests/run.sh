#!/bin/sh
# host tests of the plain-C parts of korz-epaper: sh tests/run.sh
cd "$(dirname "$0")/.." || exit 1
cc -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -I src -I . -o /tmp/korz_buddy_test tests/test_buddy_core.c src/buddy_core.c || exit 1
/tmp/korz_buddy_test
