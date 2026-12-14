/* korz-epaper: every setting of the desk buddy with its default; config/buddy_config.h (if it exists)
 * is read first, so a value written there wins. */
#pragma once

#if defined(__has_include)
#if __has_include("buddy_config.h")
#include "buddy_config.h"
#endif
#endif

#ifndef BUDDY_ENABLE_AT_BOOT
#define BUDDY_ENABLE_AT_BOOT 1
#endif
#ifndef BUDDY_WANDER_AFTER_S
#define BUDDY_WANDER_AFTER_S 300
#endif
#ifndef BUDDY_WANDER_S
#define BUDDY_WANDER_S 30
#endif
#ifndef BUDDY_SLEEP_S
#define BUDDY_SLEEP_S 60
#endif
#ifndef BUDDY_SURPRISE_S
#define BUDDY_SURPRISE_S 2
#endif
#ifndef BUDDY_PLAY_S
#define BUDDY_PLAY_S 10
#endif
#ifndef BUDDY_MANUAL_S
#define BUDDY_MANUAL_S 30
#endif
#ifndef BUDDY_ANY_KEY_INTERRUPTS
#define BUDDY_ANY_KEY_INTERRUPTS 1
#endif
#ifndef BUDDY_INTERRUPT_KEY
#define BUDDY_INTERRUPT_KEY 0x29
#endif
#ifndef BUDDY_INTERRUPT_LAYER
#define BUDDY_INTERRUPT_LAYER 2
#endif
#ifndef BUDDY_MIN_FRAME_MS
#define BUDDY_MIN_FRAME_MS 800
#endif
#ifndef BUDDY_LOOK_MIN_MS
#define BUDDY_LOOK_MIN_MS 1500
#endif
#ifndef BUDDY_LOOK_MAX_MS
#define BUDDY_LOOK_MAX_MS 3500
#endif
#ifndef BUDDY_BLINK_MIN_MS
#define BUDDY_BLINK_MIN_MS 2500
#endif
#ifndef BUDDY_BLINK_MAX_MS
#define BUDDY_BLINK_MAX_MS 6000
#endif
#ifndef BUDDY_INVERT
#define BUDDY_INVERT 1
#endif
#ifndef BUDDY_EYE_SHADE
#define BUDDY_EYE_SHADE 255
#endif
#ifndef BUDDY_BG_SHADE
#define BUDDY_BG_SHADE 0
#endif
#ifndef BUDDY_EYE_W
#define BUDDY_EYE_W 64
#endif
#ifndef BUDDY_EYE_H
#define BUDDY_EYE_H 72
#endif
#ifndef BUDDY_EYE_GAP
#define BUDDY_EYE_GAP 24
#endif
#ifndef BUDDY_EYE_RADIUS
#define BUDDY_EYE_RADIUS 22
#endif
#ifndef BUDDY_EYE_CENTER_Y
#define BUDDY_EYE_CENTER_Y 100
#endif

#if BUDDY_LOOK_MIN_MS > BUDDY_LOOK_MAX_MS || BUDDY_BLINK_MIN_MS > BUDDY_BLINK_MAX_MS
#error "buddy_config.h: a MIN is larger than its MAX"
#endif
#if BUDDY_EYE_SHADE < 0 || BUDDY_EYE_SHADE > 255 || BUDDY_BG_SHADE < 0 || BUDDY_BG_SHADE > 255
#error "buddy_config.h: a shade is 0..255"
#endif
#if BUDDY_EYE_W * 2 + BUDDY_EYE_GAP > 192 || BUDDY_EYE_H > 150
#error "buddy_config.h: the eyes do not fit on the 200 x 200 screen"
#endif
