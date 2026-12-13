#include "buddy_core.h"

#include "buddy_defaults.h"

#define MS(s) ((uint32_t)(s) * 1000U)

static uint32_t rnd(struct buddy *b)
{
	uint32_t x = b->seed ? b->seed : 0x9E3779B9U;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	b->seed = x;
	return x;
}

static uint32_t rnd_between(struct buddy *b, uint32_t lo, uint32_t hi)
{
	return lo + (hi > lo ? rnd(b) % (hi - lo + 1) : 0);
}

/* ---- the poses ---- */

#define EW BUDDY_EYE_W
#define EH BUDDY_EYE_H

static const struct buddy_pose P_OPEN = {EW, EH, 0, 0, 0, false, false};
static const struct buddy_pose P_BLINK = {EW, 8, 0, EH / 2 - 4, 0, false, false};
static const struct buddy_pose P_TIRED = {EW, EH, 0, 6, EH * 45 / 100, false, false};
static const struct buddy_pose P_SLEEPY = {EW, EH, 0, 12, EH * 70 / 100, false, false};
static const struct buddy_pose P_SLEEP = {EW, 8, 0, EH / 2 - 4, 0, false, true};
static const struct buddy_pose P_HAPPY = {EW, EH, 0, 0, 0, true, false};
static const struct buddy_pose P_SURPRISE = {EW * 5 / 4, EH * 5 / 4, 0, 0, 0, false, false};
static const struct buddy_pose P_WIDE = {EW * 9 / 8, EH * 9 / 8, 0, 0, 0, false, false};

static void look_pose(struct buddy_pose *p, int look)
{
	*p = P_OPEN;
	switch (look) {
	case 1: p->dx = -EW / 3; break;
	case 2: p->dx = EW / 3; break;
	case 3: p->dy = -EH / 4; break;
	case 4: p->dy = EH / 4; break;
	default: break;
	}
}

#define N_MOODS 6
static const struct buddy_pose *mood_pose(int i)
{
	switch (i) {
	case 0: return &P_OPEN;
	case 1: return &P_HAPPY;
	case 2: return &P_TIRED;
	case 3: return &P_SURPRISE;
	case 4: return &P_WIDE;
	default: return &P_SLEEPY;
	}
}

static void set_pose(struct buddy *b, const struct buddy_pose *p)
{
	if (b->pose.w != p->w || b->pose.h != p->h || b->pose.dx != p->dx || b->pose.dy != p->dy ||
	    b->pose.lid_top != p->lid_top || b->pose.happy != p->happy || b->pose.z != p->z) {
		b->pose = *p;
		b->dirty = true;
	}
}

static void set_state(struct buddy *b, enum buddy_state s, uint32_t now)
{
	if (b->state != s) {
		b->state = s;
		b->dirty = true;
	}
	b->since = now;
	b->look = 0;
	b->blink = false;
	b->next_look = now + rnd_between(b, BUDDY_LOOK_MIN_MS, BUDDY_LOOK_MAX_MS);
	b->next_blink = now + rnd_between(b, BUDDY_BLINK_MIN_MS, BUDDY_BLINK_MAX_MS);
}

void buddy_init(struct buddy *b, uint32_t now, uint32_t seed)
{
	*b = (struct buddy){.enabled = BUDDY_ENABLE_AT_BOOT, .seed = seed, .last_activity = now};
	b->pose = P_OPEN;
	set_state(b, ST_NORMAL, now);
	b->dirty = false;
}

static void to_normal(struct buddy *b, uint32_t now)
{
	set_state(b, ST_NORMAL, now);
	b->last_activity = now;
}

static bool eyes_showing(const struct buddy *b) { return b->state != ST_NORMAL; }

void buddy_key(struct buddy *b, uint32_t now, bool interrupt_key)
{
	b->last_activity = now;
	if (eyes_showing(b) && (BUDDY_ANY_KEY_INTERRUPTS || interrupt_key)) {
		to_normal(b, now);
	}
}

void buddy_interrupt(struct buddy *b, uint32_t now)
{
	if (eyes_showing(b)) {
		to_normal(b, now);
	}
	b->last_activity = now;
}

void buddy_motion(struct buddy *b, uint32_t now)
{
	b->last_activity = now;
	if (!b->enabled || b->blocked) {
		return;
	}
	/* only eyes that were resting or wandering are woken; a normal screen stays normal */
	if (b->state == ST_WANDER || b->state == ST_SLEEPY || b->state == ST_BLACK) {
		set_state(b, ST_SURPRISE, now);
		set_pose(b, &P_SURPRISE);
	}
}

void buddy_mood(struct buddy *b, uint32_t now)
{
	if (!b->enabled || b->blocked) {
		return;
	}
	b->last_activity = now;
	if (b->state != ST_MANUAL) {
		b->mood = 0;
	} else if (++b->mood >= N_MOODS) {
		to_normal(b, now); /* past the last mood: back to normal */
		return;
	}
	set_state(b, ST_MANUAL, now);
	set_pose(b, mood_pose(b->mood));
}

void buddy_enable(struct buddy *b, uint32_t now, int how)
{
	b->enabled = how == 2 ? !b->enabled : how == 1;
	if (!b->enabled && eyes_showing(b)) {
		to_normal(b, now);
	}
	b->last_activity = now;
}

void buddy_block(struct buddy *b, uint32_t now, bool blocked)
{
	if (blocked == b->blocked) {
		return;
	}
	b->blocked = blocked;
	b->last_activity = now; /* the other screen was in use: the quiet time starts over */
	if (blocked && eyes_showing(b)) {
		to_normal(b, now);
	}
}

static uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }

/* the looking and blinking of eyes that are awake */
static void alive(struct buddy *b, uint32_t now, bool varied)
{
	if (elapsed(now, b->next_blink) < 0x80000000U) {
		b->blink = true;
		b->next_blink = now + rnd_between(b, BUDDY_BLINK_MIN_MS, BUDDY_BLINK_MAX_MS);
		set_pose(b, &P_BLINK);
		return;
	}
	if (b->blink) { /* a blink lasts one frame */
		b->blink = false;
		struct buddy_pose p;

		look_pose(&p, b->look);
		set_pose(b, &p);
		return;
	}
	if (elapsed(now, b->next_look) < 0x80000000U) {
		b->next_look = now + rnd_between(b, BUDDY_LOOK_MIN_MS, BUDDY_LOOK_MAX_MS);
		if (varied && rnd(b) % 3 == 0) {
			set_pose(b, mood_pose(1 + rnd(b) % (N_MOODS - 1)));
			b->look = 0;
		} else {
			b->look = 1 + rnd(b) % 4;
			if (rnd(b) % 4 == 0) {
				b->look = 0;
			}
			struct buddy_pose p;

			look_pose(&p, b->look);
			set_pose(b, &p);
		}
	}
}

bool buddy_tick(struct buddy *b, uint32_t now)
{
	uint32_t idle = elapsed(now, b->last_activity);

	switch (b->state) {
	case ST_NORMAL:
		if (b->enabled && !b->blocked && idle >= MS(BUDDY_WANDER_AFTER_S)) {
			set_state(b, ST_WANDER, now);
			set_pose(b, &P_OPEN);
		}
		break;
	case ST_WANDER:
		if (elapsed(now, b->since) >= MS(BUDDY_WANDER_S)) {
			set_state(b, ST_SLEEPY, now);
			set_pose(b, &P_SLEEPY);
		} else {
			alive(b, now, false);
		}
		break;
	case ST_SLEEPY: /* half closed for a moment, then asleep */
		if (elapsed(now, b->since) >= MS(BUDDY_SLEEP_S)) {
			set_state(b, ST_BLACK, now);
		} else if (elapsed(now, b->since) >= 3000U) {
			set_pose(b, &P_SLEEP);
		}
		break;
	case ST_BLACK:
		break;
	case ST_SURPRISE:
		if (elapsed(now, b->since) >= MS(BUDDY_SURPRISE_S)) {
			set_state(b, ST_PLAY, now);
			set_pose(b, &P_OPEN);
		}
		break;
	case ST_PLAY:
		if (elapsed(now, b->since) >= MS(BUDDY_PLAY_S)) {
			to_normal(b, now);
		} else {
			alive(b, now, true);
		}
		break;
	case ST_MANUAL:
		if (elapsed(now, b->since) >= MS(BUDDY_MANUAL_S)) {
			to_normal(b, now);
		}
		break;
	}
	bool d = b->dirty;

	b->dirty = false;
	return d;
}

enum buddy_screen buddy_screen(const struct buddy *b)
{
	return b->state == ST_NORMAL ? BS_NORMAL : b->state == ST_BLACK ? BS_BLACK : BS_EYES;
}

uint32_t buddy_next_ms(const struct buddy *b, uint32_t now)
{
	if (b->state == ST_BLACK) {
		return 0xFFFFFFFFU; /* nothing happens until something wakes it */
	}
	if (b->state == ST_NORMAL) {
		uint32_t at = b->last_activity + MS(BUDDY_WANDER_AFTER_S), left = at - now;

		return !b->enabled || left >= 0x80000000U ? 1000U : (left < 1000U ? left + 1U : 1000U);
	}
	return 250U;
}
