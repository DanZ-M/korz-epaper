/* korz-epaper desk buddy: the eyes shown after a quiet time. */
#pragma once

#include <zephyr/kernel.h>

#if IS_ENABLED(CONFIG_KORZ_EPD_BUDDY)
/* the dongle moved (korz-imu calls this): wakes sleeping eyes with a surprise */
void korz_buddy_motion(void);
/* BUDDY_MOOD / BUDDY_OFF / BUDDY_ON / BUDDY_TOGGLE (dt-bindings/korz/buddy.h) */
void korz_buddy_command(int cmd);
#else
static inline void korz_buddy_motion(void) {}
static inline void korz_buddy_command(int cmd) { (void)cmd; }
#endif
