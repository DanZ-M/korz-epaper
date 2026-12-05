/* korz-epaper: live tuning of the fast driver, for the &epdt behavior */
#pragma once

#include <stdint.h>

/* what and action: see dt-bindings/korz/epd_tune.h. Safe from any thread; the heavy actions (type,
 * test) run on the system work queue. Returns 0, or -EINVAL / -ENODEV. */
int korz_epd_tune(uint8_t what, uint8_t action);
