/* test.c: the rules' tests. Runs on any computer: tests/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include "autopilot.h"

extern vec *engine_test_target;
static int fails, checks;
static const char *group;

#define CHECK(x, ...) do { checks++; if (!(x)) { if (++fails <= 12) \
	printf("FAIL %s:%d (%s) %s: ", __FILE__, __LINE__, group, #x), printf(__VA_ARGS__), puts(""); } } while (0)

static struct input none, fwd = { 0, -1, 0 }, press = { 0, 0, 1 };

/* past the faceoff: live play, with the puck where a test wants it */
static void live(int level)
{
	engine_start(level, 42);
	while (G.phase != PH_LIVE) {
		struct input in = { 0, 0, G.phase == PH_DRAW && (G.now & 4) };
		engine_step(&in);
	}
	engine_step(&none);
	G.pass_to = -1;
	G.pv.x = G.pv.y = 0;
	G.poke_wait = 0;
}

static void put(pos *p, double x, double y) { p->x = x * 16777216; p->y = y * 16777216; }

static void maths(void)
{
	double worst = 0, worstl = 0;
	u32 s = 1;
	int i, seen = 0;

	group = "maths";
	for (i = 0; i < 200000; i++) {
		i16 x = rnd_in(&s, -20000, 20000) >> (i & 7), y = rnd_in(&s, -20000, 20000) >> (i & 7), l;
		double r = hypot(x, y), e;
		vec n;

		if (r < 64)
			continue;
		l = norm(x, y, &n);
		e = hypot(n.x / 16384.0 - x / r, n.y / 16384.0 - y / r);
		if (e > worst)
			worst = e;
		e = fabs(l - r) / r;
		if (e > worstl && r > 256)
			worstl = e;
	}
	CHECK(worst < .02, "direction off by %f", worst);
	CHECK(worstl < .02, "length off by %f", worstl);
	for (i = 0; i < 256; i++)
		CHECK(abs(isin(i) - (int)lround(16384 * sin(i * M_PI / 128))) <= 1, "sine of %d", i);
	for (i = 0; i < 100000; i++) {
		i16 v = rnd_in(&s, -3, 3);

		CHECK(v >= -3 && v <= 3, "%d", v);
		seen |= 1 << (v + 3);
	}
	CHECK(seen == 127, "every value comes up: %x", seen);
}

static void shapes(void)
{
	pos p;
	vec v;
	i16 hit;

	group = "shapes";
	CHECK(abs(board_distance(FX(42), FX(52)) + FX(38)) < 8, "%d", board_distance(FX(42), FX(52)));
	CHECK(board_distance(FX(4), FX(5)) > FX(4), "the corner is round");
	put(&p, 79.9, 52);
	v.x = VEL(100), v.y = 0;
	hit = hit_boards(&p, &v, FX(1.5), 200);
	CHECK(hit == VEL(100) && p.x == POS(78.5), "the right boards");
	CHECK(abs(v.x + VEL(78)) < 40, "comes back at .78: %d", v.x);
	/* the side of a net stops the puck; its mouth lets it in */
	put(&p, 34, 11.5);
	v.x = VEL(50), v.y = 0;
	CHECK(hit_net(1, &p, &v, FX(1.5), 1, 102) > 0 && v.x < 0, "the side of the net");
	put(&p, 42, 13);
	v.x = 0, v.y = -VEL(50);
	CHECK(hit_net(1, &p, &v, FX(1.5), 1, 102) == 0 && v.y < 0, "the mouth");
	put(&p, 35.5, 15.5);
	v.x = 0, v.y = -VEL(50);
	CHECK(hit_posts(1, &p, &v, FX(1.5)) > 0 && v.y > 0, "off the post");
}

static void goals(void)
{
	group = "goals";
	live(ROOKIE);
	put(&G.pk, 42, 20);
	put(&G.sk[1].p, 10, 50);
	G.pv.y = -VEL(100);
	while (G.phase == PH_LIVE && G.now < 2000)
		engine_step(&none);
	CHECK(G.goals[YOU] == 1 && (G.events & EV_GOAL_YOU), "in the top net, yours");
	while (G.phase == PH_GOAL)
		engine_step(&none);
	CHECK(G.phase == PH_FACEOFF, "then a faceoff");
	live(ROOKIE);
	put(&G.pk, 42, 84);
	G.pv.y = VEL(100);
	put(&G.sk[0].p, 10, 50);
	while (G.phase == PH_LIVE && G.now < 2000)
		engine_step(&none);
	CHECK(G.goals[CPU] == 1, "in the bottom net, theirs");
	/* from behind the net it can't go in */
	live(ROOKIE);
	put(&G.pk, 42, 7);
	G.pv.y = VEL(60);
	put(&G.sk[1].p, 10, 50);
	{ int i; for (i = 0; i < 60; i++) engine_step(&none); }
	CHECK(G.goals[YOU] == 0, "not through the back");
}

static void skating(void)
{
	int i;
	double y;

	group = "skating";
	live(ROOKIE);
	put(&G.pk, 10, 90);
	put(&G.sk[1].p, 70, 90);
	put(&G.sk[0].p, 20, 85);
	G.sk[0].v.x = G.sk[0].v.y = 0;
	for (i = 0; i < 30; i++)
		engine_step(&fwd);
	CHECK(abs(-G.sk[0].v.y - VEL(64)) < 60, "top speed 64: %f", -G.sk[0].v.y * 60 / 4096.);
	y = UY(G.sk[0].p);
	for (i = 0; i < 60; i++)
		engine_step(&none);
	CHECK(G.sk[0].v.y == 0 || abs(G.sk[0].v.y) < VEL(1), "stops when the keys are let go");
	CHECK(y - UY(G.sk[0].p) < 8, "soon: %f", y - UY(G.sk[0].p));
	/* out of their crease */
	live(PRO);
	put(&G.sk[0].p, 42, 30);
	for (i = 0; i < 90; i++) {
		put(&G.pk, 75, 60);
		G.pv.x = G.pv.y = 0;
		engine_step(&fwd);
	}
	CHECK(UY(G.sk[0].p) > 14 + 7.4, "stopped at the crease: %f", UY(G.sk[0].p));
}

static void shots(void)
{
	int i;

	group = "shots";
	live(ROOKIE);
	put(&G.sk[0].p, 42, 50);
	put(&G.pk, 42, 44);
	put(&G.sk[1].p, 10, 90);
	engine_step(&press);
	CHECK(G.charge == 1 || G.charge == 2, "winding up");
	engine_step(&none);
	CHECK(G.events & EV_SHOT, "a tap shoots");
	CHECK(fabs(hypot(G.pv.x, G.pv.y) * 60 / 4096 - 120) < 4, "a wrist shot, 120: %f", hypot(G.pv.x, G.pv.y) * 60 / 4096);
	live(ROOKIE);
	put(&G.sk[0].p, 42, 60);
	put(&G.pk, 42, 54);
	put(&G.sk[1].p, 10, 95);
	for (i = 0; i < 34; i++)
		engine_step(&press);
	CHECK(charge_level() == 256, "full after half a second: %d", charge_level());
	engine_step(&none);
	CHECK(fabs(hypot(G.pv.x, G.pv.y) * 60 / 4096 - 134) < 4, "a slap shot, 135: %f", hypot(G.pv.x, G.pv.y) * 60 / 4096);
	/* held too long, it goes by itself */
	live(ROOKIE);
	put(&G.sk[0].p, 42, 60);
	put(&G.pk, 42, 54);
	for (i = 0; i < 140 && !(G.events & EV_SHOT); i++) {
		put(&G.sk[1].p, 10, 95);
		G.sk[1].v.x = G.sk[1].v.y = 0;
		engine_step(&press);
	}
	CHECK(i > 130 && i < 138, "fires by itself after 2.25 s: %d steps", i);
	/* a poke always works on Rookie */
	live(ROOKIE);
	put(&G.sk[0].p, 42, 62.5);
	put(&G.sk[1].p, 42, 45);
	put(&G.pk, 42, 51.5);
	engine_step(&press);
	CHECK(G.fumble && G.control == YOU && G.pv.y < 0, "poked loose");
	CHECK(G.poke_wait, "and not again at once");
}

static void saves(void)
{
	int n, saved = 0, in = 0;

	group = "saves";
	for (n = 0; n < 200; n++) {
		live(PRO);
		G.seed = n * 7919 + 1;
		put(&G.pk, 42, 40);
		put(&G.sk[0].p, 42, 46);
		put(&G.sk[1].p, 10, 90);
		engine_step(&press);
		engine_step(&none);
		while (G.phase == PH_LIVE && G.now < 3000 && !G.saves[CPU])
			engine_step(&none);
		saved += G.saves[CPU], in += G.goals[YOU];
	}
	CHECK(saved > 20 && in > 20, "some are stopped (%d) and some go in (%d)", saved, in);
}

static void whole_games(void)
{
	int level, n;

	group = "whole games";
	for (level = 0; level < 3; level++)
		for (n = 0; n < 60; n++) {
			struct auto_state a = { 7919u * (n + 1), 0, 0, 0, 0 };
			int periods = 1, was = 1;

			engine_start(level, 99991u * (n + 1));
			while (G.phase != PH_OVER && G.now < 60 * 900) {
				double tx, ty;
				struct input in = autopilot(&a, &tx, &ty);
				vec tv = { tx * 256, ty * 256 };
				int i;

				engine_test_target = &tv;
				engine_step(&in);
				if (G.period != was)
					periods++, was = G.period;
				for (i = 0; i < 2; i++)
					if (board_distance(G.sk[i].p.x >> 16, G.sk[i].p.y >> 16) > -FX(3.2)) {	/* (a net squeezes them .2 into the boards, as in the original) */
						CHECK(0, "skater %d off the ice at %f %f", i, UX(G.sk[i].p), UY(G.sk[i].p));
						goto out;
					}
				if (board_distance(G.pk.x >> 16, G.pk.y >> 16) > -FX(1.3)) {
					CHECK(0, "the puck's off the ice at %f %f", UX(G.pk), UY(G.pk));
					goto out;
				}
				if (hypot(G.pv.x, G.pv.y) * 60 / 4096 > 140) {
					CHECK(0, "the puck's too fast");
					goto out;
				}
			}
out:
			engine_test_target = 0;
			CHECK(G.phase == PH_OVER, "the game ends");
			CHECK(periods == 3 || periods == 4, "%d periods", periods);
			CHECK(G.shots[YOU] == G.goals[YOU] + G.saves[CPU] && G.shots[CPU] == G.goals[CPU] + G.saves[YOU],
			      "shots are goals and saves");
			CHECK((G.winner < 0) == (G.goals[0] == G.goals[1]), "the winner has more");
			CHECK(G.winner >= 0 || periods == 4, "a tie only after overtime");
			CHECK(periods == 3 || abs(G.goals[0] - G.goals[1]) <= 1, "overtime is sudden death");
		}
}

static void same_again(void)
{
	struct game one;
	int i, k;

	group = "same again";
	for (k = 0; k < 2; k++) {
		engine_start(PRO, 7);
		for (i = 0; i < 8000; i++) {
			struct input in = { (i >> 5) % 3 - 1, (i >> 6) % 3 - 1, (i >> 3) & 1 };
			engine_step(&in);
		}
		if (!k)
			one = G;
	}
	CHECK(!memcmp(&one, &G, sizeof G), "the same seed and keys, the same game");
}

int main(void)
{
	maths();
	shapes();
	goals();
	skating();
	shots();
	saves();
	whole_games();
	same_again();
	printf("%d checks, %d failed\n", checks, fails);
	return fails != 0;
}
