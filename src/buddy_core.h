/* korz-epaper desk buddy: the state machine and the poses of the eyes. Plain C, no Zephyr, so it is
 * tested on the computer (tests/test_buddy_core.c). Times are milliseconds from any clock. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum buddy_screen {
	BS_NORMAL, /* the buddy is hidden: the normal screen */
	BS_EYES,
	BS_BLACK, /* resting */
};

/* the eyes: sizes and offsets in pixels, from BUDDY_EYE_* */
struct buddy_pose {
	int16_t w, h;       /* each eye */
	int16_t dx, dy;     /* looking: both eyes move by this */
	int16_t lid_top;    /* a black lid covers this much of the top of each eye */
	bool happy;         /* a black curve eats the bottom of each eye: ^ ^ */
	bool z;             /* a z beside the eyes */
};

enum buddy_state {
	ST_NORMAL,
	ST_WANDER,
	ST_SLEEPY,
	ST_BLACK,
	ST_SURPRISE,
	ST_PLAY,
	ST_MANUAL,
};

struct buddy {
	enum buddy_state state;
	bool enabled;
	bool blocked;           /* another screen has the display (the calculator) */
	uint32_t since;         /* when the state began */
	uint32_t last_activity;
	uint32_t next_look, next_blink;
	uint32_t seed;
	uint8_t mood;           /* manual mood index */
	int8_t look;            /* 0 centre, 1 left, 2 right, 3 up, 4 down */
	bool blink;
	struct buddy_pose pose;
	bool dirty;             /* the picture changed since the last buddy_take_change() */
};

void buddy_init(struct buddy *b, uint32_t now, uint32_t seed);
/* a key was pressed: resets the quiet time; interrupts the eyes when it is the interrupt key or
 * BUDDY_ANY_KEY_INTERRUPTS is on */
void buddy_key(struct buddy *b, uint32_t now, bool interrupt_key);
/* the dongle moved: resets the quiet time; wakes the eyes with a surprise */
void buddy_motion(struct buddy *b, uint32_t now);
/* the normal screen again, at once (the interrupt layer, ESC) */
void buddy_interrupt(struct buddy *b, uint32_t now);
/* the mood key: eyes with the next mood; after the last one the normal screen */
void buddy_mood(struct buddy *b, uint32_t now);
/* 0 off, 1 on, 2 toggle */
void buddy_enable(struct buddy *b, uint32_t now, int how);
void buddy_block(struct buddy *b, uint32_t now, bool blocked);
/* advance the clock; true when the picture changed */
bool buddy_tick(struct buddy *b, uint32_t now);

enum buddy_screen buddy_screen(const struct buddy *b);
/* ms until the next tick is worth running (for a slow timer while nothing happens) */
uint32_t buddy_next_ms(const struct buddy *b, uint32_t now);
