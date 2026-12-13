/* host test of the desk buddy state machine: sh tests/run.sh */
#include <stdio.h>
#include "buddy_core.h"
#include "buddy_defaults.h"

static int fails, checks;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

static struct buddy B;
static uint32_t T;

/* run the clock for s seconds in 250 ms ticks */
static void run(int s) { for (int i = 0; i < s * 4; i++) { T += 250; buddy_tick(&B, T); } }
static void fresh(void) { T = 1000000; buddy_init(&B, T, 12345); }

int main(void)
{
	fresh();
	CHECK(buddy_screen(&B) == BS_NORMAL, "starts normal");
	run(299);
	CHECK(buddy_screen(&B) == BS_NORMAL, "normal before 300 s");
	run(2);
	CHECK(buddy_screen(&B) == BS_EYES && B.state == ST_WANDER, "eyes after 300 s");
	run(27);
	CHECK(B.state == ST_WANDER, "still wandering at 328 s");
	run(4);
	CHECK(B.state == ST_SLEEPY && B.pose.lid_top > 0, "sleepy after wandering");
	run(5);
	CHECK(B.pose.z && B.pose.h < 20, "asleep with a z");
	run(50);
	CHECK(B.state == ST_SLEEPY, "asleep for a minute");
	run(10);
	CHECK(buddy_screen(&B) == BS_BLACK, "black after 60 s of sleep (6.5 min in all)");
	run(600);
	CHECK(buddy_screen(&B) == BS_BLACK, "rests in black");

	/* movement: surprise, 10 s of play, normal */
	buddy_motion(&B, T);
	CHECK(B.state == ST_SURPRISE && buddy_screen(&B) == BS_EYES && B.pose.w > BUDDY_EYE_W, "surprise on movement");
	run(3);
	CHECK(B.state == ST_PLAY, "random moods after the surprise");
	int changes = 0;
	for (int i = 0; i < 36; i++) { T += 250; changes += buddy_tick(&B, T); }
	CHECK(changes > 2, "the eyes change while playing");
	run(2);
	CHECK(buddy_screen(&B) == BS_NORMAL, "normal 10 s after the surprise");

	/* quiet time starts over after the animation */
	run(290);
	CHECK(buddy_screen(&B) == BS_NORMAL, "no eyes right away again");

	/* an interrupt in every state */
	for (int s = 0; s < 3; s++) {
		fresh();
		run(s == 0 ? 305 : s == 1 ? 340 : 400);
		CHECK(buddy_screen(&B) != BS_NORMAL, "eyes are showing before the interrupt");
		buddy_key(&B, T, true);
		CHECK(buddy_screen(&B) == BS_NORMAL, "the interrupt key brings the normal screen");
	}
	fresh(); run(305);
	buddy_interrupt(&B, T);
	CHECK(buddy_screen(&B) == BS_NORMAL, "interrupt (layer)");
	run(290);
	CHECK(buddy_screen(&B) == BS_NORMAL, "and the quiet time starts over");

	/* movement on a normal screen only resets the quiet time */
	fresh(); run(200);
	buddy_motion(&B, T);
	CHECK(buddy_screen(&B) == BS_NORMAL, "movement does not open eyes on a normal screen");
	run(250);
	CHECK(buddy_screen(&B) == BS_NORMAL, "and it postponed them");
	run(60);
	CHECK(buddy_screen(&B) == BS_EYES, "then they come");

	/* keys keep it away */
	fresh();
	for (int i = 0; i < 20; i++) { run(100); buddy_key(&B, T, false); }
	CHECK(buddy_screen(&B) == BS_NORMAL, "typing keeps the normal screen");

	/* mood key */
	fresh();
	buddy_mood(&B, T);
	CHECK(B.state == ST_MANUAL && buddy_screen(&B) == BS_EYES, "mood key shows eyes");
	buddy_mood(&B, T);
	CHECK(B.mood == 1 && B.pose.happy, "next mood is happy");
	for (int i = 0; i < 4; i++) buddy_mood(&B, T);
	CHECK(B.state == ST_MANUAL && B.mood == 5, "last mood");
	buddy_mood(&B, T);
	CHECK(buddy_screen(&B) == BS_NORMAL, "after the last mood: normal");
	buddy_mood(&B, T);
	run(31);
	CHECK(buddy_screen(&B) == BS_NORMAL, "a mood times out");

	/* off / on / toggle / blocked */
	fresh(); buddy_enable(&B, T, 0); run(400);
	CHECK(buddy_screen(&B) == BS_NORMAL, "off: no eyes");
	buddy_enable(&B, T, 2); run(305);
	CHECK(buddy_screen(&B) == BS_EYES, "toggled on");
	fresh(); buddy_block(&B, T, true); run(400);
	CHECK(buddy_screen(&B) == BS_NORMAL, "blocked (calculator): no eyes");
	buddy_block(&B, T, false); run(100);
	CHECK(buddy_screen(&B) == BS_NORMAL, "unblocked: the quiet time starts over");
	run(205);
	CHECK(buddy_screen(&B) == BS_EYES, "then they come");
	fresh(); run(305); buddy_block(&B, T, true);
	CHECK(buddy_screen(&B) == BS_NORMAL, "blocking closes the eyes");

	/* the clock wraps */
	T = 0xFFFFFF00U; buddy_init(&B, T, 7); run(305);
	CHECK(buddy_screen(&B) == BS_EYES, "works across the 32-bit wrap");

	/* next tick hint */
	fresh();
	CHECK(buddy_next_ms(&B, T) == 1000U, "slow ticks while normal");
	run(299);
	CHECK(buddy_next_ms(&B, T) <= 1001U, "ticks soon before the eyes");
	fresh(); run(305);
	CHECK(buddy_next_ms(&B, T) == 250U, "fast ticks with eyes");
	run(100);
	CHECK(buddy_next_ms(&B, T) == 0xFFFFFFFFU, "no ticks in black");

	printf("%d checks, %d failed\n", checks, fails);
	return fails != 0;
}
