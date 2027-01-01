/* SPDX-License-Identifier: GPL-2.0-only */
/* test.c: the rules' tests. Runs on any computer: tests/run.sh */
#include "check.h"
#include "autopilot.h"

extern vec *engine_test_target;	/* where you skate to, in place of the keys (engine.c) */

/* no keys; up; Space; X; C */
static struct input none, fwd = { 0, -1, 0, 0, 0, 0 }, press = { 0, 0, 1, 0, 0, 0 },
		    pass = { 0, 0, 0, 1, 0, 0 }, call = { 0, 0, 0, 0, 1, 0 };

static int side = 1;	/* skaters a side */

/* past the faceoff: live play, with the puck where a test wants it */
static void live(int level)
{
	engine_start(level, side, 42);
	while (G.phase != PH_LIVE) {
		struct input in = { 0, 0, G.phase == PH_DRAW && (G.now & 4), 0, 0, 0 };
		engine_step(&in);
	}
	engine_step(&none);
	G.pass_to = -1;
	G.pv.x = G.pv.y = 0;
	G.poke_wait = 0;
}

static void put(pos *p, double x, double y) { p->x = x * 16777216; p->y = y * 16777216; }

/* the whole-number maths against the computer's own */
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

/* boards, corners, and what bounces off them */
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

/* what counts as a goal, and what follows one */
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

/* getting up to speed and stopping */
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

/* winding up, letting go, and how hard */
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
	CHECK(G.m[1].fumble && G.control == YOU && G.pv.y < 0, "poked loose");
	CHECK(G.poke_wait, "and not again at once");
}

/* a goalie saves most of the same shot, and not all */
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

/* full games by the test player: they end, and everything adds up */
static void whole_games(void)
{
	int level, n, assists = 0;

	group = side == 1 ? "whole games" : "whole games, 2 on 2";
	for (level = 0; level < 3; level++)
		for (n = 0; n < 60; n++) {
			struct auto_state a = { 7919u * (n + 1), 0, 0, 0, 0 };
			int periods = 1, was = 1;

			engine_start(level, side, 99991u * (n + 1));
			while (G.phase != PH_OVER && G.now < 60 * 900) {
				double tx, ty;
				struct input in = autopilot(&a, &tx, &ty);
				vec tv = { tx * 256, ty * 256 };
				int i;

				engine_test_target = &tv;
				engine_step(&in);
				if (!G.so && G.period != was)
					periods++, was = G.period;
				for (i = 0; i < G.n; i++)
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
			{
				int i, yours = G.by[NSKATERS - 1], theirs = G.by[NSKATERS], helped = 0;

				for (i = 0; i < 2 * side; i++)
					*(i < side ? &yours : &theirs) += G.by[i];
				for (i = 0; i <= NSKATERS; i++)
					helped += G.helped[i];
				CHECK(yours == G.goals[YOU] && theirs == G.goals[CPU], "every goal is someone's");
				CHECK(helped <= yours + theirs, "and has one assist at most");
				assists += helped;
			}
			CHECK(G.winner >= 0 && !!G.so == (G.goals[0] == G.goals[1]), "there's always a winner, by a shootout if it's tied");
			CHECK(G.so ? G.so_goals[G.winner] > G.so_goals[!G.winner] : G.goals[G.winner] > G.goals[!G.winner], "who has more");
			CHECK(!G.so || (periods == 4 && G.so == 2), "a shootout only after overtime");
			CHECK(periods == 3 || abs(G.goals[0] - G.goals[1]) <= 1, "overtime is sudden death");
		}
	CHECK(side == 1 || assists > 60, "passes lead to goals: %d assists in 180 games", assists);
}

/* the same start and keys make the same game, to the last byte */
static void same_again(void)
{
	struct game one;
	int i, k;

	group = "same again";
	for (k = 0; k < 2; k++) {
		engine_start(PRO, side, 7);
		for (i = 0; i < 8000; i++) {
			struct input in = { (i >> 5) % 3 - 1, (i >> 6) % 3 - 1, (i >> 3) & 1, (i >> 4) & 1, (i >> 9) & 1, 0 };
			engine_step(&in);
		}
		if (!k)
			one = G;
	}
	CHECK(!memcmp(&one, &G, sizeof G), "the same seed and keys, the same game");
}

/* everyone where a test wants them, standing still, the puck on skater i */
static void set(double x0, double y0, double x1, double y1, double x2, double y2, double x3, double y3, int i)
{
	int k;

	put(&G.sk[0].p, x0, y0), put(&G.sk[1].p, x1, y1), put(&G.sk[2].p, x2, y2), put(&G.sk[3].p, x3, y3);
	for (k = 0; k < 4; k++) {
		G.sk[k].v.x = G.sk[k].v.y = 0;
		G.m[k].think = G.m[k].idea = G.m[k].crash = G.m[k].dash = G.m[k].fumble = 0;
	}
	G.pk = G.sk[i].p;
	G.pk.y += i < 2 ? -POS(5) : POS(5);
	G.pv.x = G.pv.y = 0;
	G.pass_to = G.timer_by = G.shot_by = -1;
	G.call = G.m[1].open_wait = G.poke_wait = 0;
}

static double apart(int i, int j) { return hypot(UX(G.sk[i].p) - UX(G.sk[j].p), UY(G.sk[i].p) - UY(G.sk[j].p)); }

/* the puck over their line (or yours), last played by skater i of that side */
static void tap_in(int who, int i, int feeder)
{
	const int top = who == YOU;

	G.touch = G.control = who;
	G.latest[who] = i;
	G.feed[who] = feeder;
	G.go[!who].p.x = POS(10);
	put(&G.pk, 42, top ? 15 : 89);
	G.pv.x = 0, G.pv.y = top ? -VEL(60) : VEL(60);
	for (i = 0; i < 20 && G.phase == PH_LIVE; i++)
		engine_step(&none);
}

/* whose goal and whose assist it was */
static void box_score(void)
{
	int i;

	group = "box score";
	side = 2;
	live(PRO);
	CHECK(G.feed[YOU] == -1 && G.feed[CPU] == -1, "nobody's set anyone up yet");
	set(20, 60, 64, 60, 10, 50, 74, 50, 0);
	tap_in(YOU, 1, 0);
	CHECK(G.goals[YOU] == 1 && G.by[1] == 1 && !G.by[0] && G.helped[0] == 1 && !G.helped[1], "your teammate's, from your pass");
	live(PRO);
	set(20, 60, 64, 60, 10, 50, 74, 50, 0);
	tap_in(YOU, 0, 0);
	CHECK(G.by[0] == 1 && !G.helped[0], "nobody sets up their own");
	live(PRO);
	set(20, 60, 64, 60, 10, 50, 74, 50, 0);
	G.feed[CPU] = 3;
	tap_in(CPU, 2, 3);
	CHECK(G.goals[CPU] == 1 && G.by[2] == 1 && G.helped[3] == 1, "the CPU's wing sets up its center");
	/* a pass counts till the other side has the puck */
	live(PRO);
	set(25, 60, 58, 48, 10, 20, 74, 20, 0);
	engine_step(&pass);
	CHECK(G.feed[YOU] == 0 && G.latest[YOU] == 0, "your pass");
	for (i = 0; i < 60 && G.latest[YOU] != 1; i++)
		engine_step(&none);
	CHECK(G.latest[YOU] == 1 && G.feed[YOU] == 0, "your teammate has it");
	set(25, 60, 58, 48, 42, 52, 74, 20, 2);
	G.pv.x = 0, G.pv.y = -VEL(6);
	for (i = 0; i < 60 && G.control != CPU; i++)
		engine_step(&none);
	CHECK(G.control == CPU && G.feed[YOU] == -1, "and then the CPU does");
	/* an extra skater has a line of its own */
	live(PRO);
	CHECK(box_line(0) == 0 && box_line(3) == 3, "a line each");
	G.extra = 4, G.sk[4].side = CPU;
	CHECK(box_line(4) == NSKATERS, "the CPU's extra skater");
	G.sk[4].side = YOU;
	CHECK(box_line(4) == NSKATERS - 1, "yours");
	/* the percentages, in thousandths and hundredths */
	engine_start(PRO, 2, 3);
	CHECK(save_rate(YOU) == -1 && draw_rate(YOU) == -1, "nothing to go by");
	G.saves[YOU] = 8, G.goals[CPU] = 1;
	CHECK(save_rate(YOU) == 889, "8 of 9: %d", save_rate(YOU));
	G.goals[CPU] = 2, G.empty[CPU] = 1;
	CHECK(save_rate(YOU) == 889, "an empty net's isn't the goalie's");
	G.goals[CPU] = G.empty[CPU] = 0;
	CHECK(save_rate(YOU) == 1000, "every one");
	G.draws = 8, G.draws_won = 5;
	CHECK(draw_rate(YOU) == 63 && draw_rate(CPU) == 38, "%d and %d", draw_rate(YOU), draw_rate(CPU));
	engine_start(ROOKIE, 1, 3);
	G.saves[YOU] = 3;
	CHECK(save_rate(YOU) == -1, "no goalies in Rookie's 1 on 1");
	side = 1;
}

/* yours, your teammate's and theirs */
static void passing(void)
{
	int i, n, got, over;

	group = "passing";
	/* the pass goes to your teammate, leading them */
	for (got = n = 0; n < 50; n++) {
		live(PRO);
		G.seed = n * 7919 + 1;
		set(25, 60, 58, 48, 10, 20, 74, 20, 0);
		engine_step(&pass);
		CHECK((G.events & EV_PASS) && G.pass_to == 1 && G.pass_feed, "a pass");
		CHECK(G.pv.x > 0 && G.pv.y < 0, "toward your teammate: %d, %d", G.pv.x, G.pv.y);
		for (i = 0; i < 60 && G.pass_to == 1; i++)
			engine_step(&none);
		got += G.control == YOU && hypot(UX(G.pk) - UX(G.sk[1].p), UY(G.pk) - UY(G.sk[1].p)) < 9.5;
	}
	CHECK(got > 40, "%d of 50 clear passes get there", got);
	/* its speed is by how far */
	live(PRO);
	set(30, 60, 52, 60, 10, 20, 74, 20, 0);
	engine_step(&pass);
	i = hypot(G.pv.x, G.pv.y) * 60 / 4096;
	CHECK(i >= 76 && i <= 84, "80 for 22 units: %d", i);
	/* straight off a pass you shoot harder, and the puck won at a draw isn't one */
	live(PRO);
	set(42, 40, 20, 50, 10, 80, 74, 80, 0);
	G.timer_by = 0, G.timer_left = 30;
	engine_step(&press);
	CHECK(G.events & EV_SHOT, "a one-timer goes at once");
	CHECK(fabs(hypot(G.pv.x, G.pv.y) * 60 / 4096 - 132) < 4, "132: %f", hypot(G.pv.x, G.pv.y) * 60 / 4096);
	live(PRO);
	set(42, 40, 20, 50, 10, 80, 74, 80, 0);
	G.pass_to = 0, G.pass_left = 60, G.pass_feed = 0;
	put(&G.pk, 42, 35);
	G.pv.y = VEL(70);
	engine_step(&none);
	engine_step(&none);
	CHECK(G.timer_by < 0 && G.pass_to < 0, "not off a draw");
	set(42, 40, 20, 50, 10, 80, 74, 80, 0);
	G.pass_to = 0, G.pass_left = 60, G.pass_feed = 1;
	put(&G.pk, 42, 35);
	G.pv.y = VEL(70);
	engine_step(&none);
	engine_step(&none);
	CHECK(G.timer_by == 0, "but off a pass");
	/* calling for it: at once if the lane's clear */
	live(PRO);
	set(25, 40, 60, 60, 10, 90, 74, 90, 1);
	engine_step(&call);
	if (!(G.events & EV_PASS))	/* (your teammate thinks every other step) */
		engine_step(&call);
	CHECK((G.events & EV_PASS) && G.pass_to == 0, "passed back when you call");
	CHECK(G.m[1].dash, "and your teammate goes to the net");
	/* one in the way: it holds on up to .4 s, then passes whatever */
	for (over = n = 0; n < 20; n++) {
		live(PRO);
		G.seed = n * 7919 + 1;
		set(20, 40, 64, 40, 50, 40, 36, 40, 1);
		G.pk.x = G.sk[1].p.x - POS(5), G.pk.y = G.sk[1].p.y;
		for (i = 0; i < 60 && !(G.events & EV_PASS); i++) {
			put(&G.sk[2].p, 50, 40), put(&G.sk[3].p, 36, 40);
			G.m[2].fumble = G.m[3].fumble = 9;
			engine_step(&call);
		}
		if (i > 3 && i <= 28)
			over++;
	}
	CHECK(over >= 15, "held for a lane, but not for long: %d of 20", over);
	/* and the call runs out */
	live(PRO);
	set(25, 80, 60, 80, 42, 30, 60, 30, 2);
	engine_step(&call);
	CHECK(G.call == SECS(3) || G.call == SECS(3) - 1, "a call lasts 3 s: %d", G.call);
	/* you can't poke your own pass, or your teammate */
	live(PRO);
	set(42, 60, 42, 50, 10, 20, 74, 20, 1);
	put(&G.pk, 42, 55);
	engine_step(&press);
	CHECK(!(G.events & EV_SHOT) || G.control == YOU, "not your teammate");
	CHECK(!G.m[1].fumble, "who keeps it");
	/* there's no passing in 1 on 1 */
	side = 1;
	live(ROOKIE);
	put(&G.sk[0].p, 42, 50), put(&G.pk, 42, 44), put(&G.sk[1].p, 10, 90);
	engine_step(&pass);
	engine_step(&call);
	CHECK(!G.call && G.pass_to < 0, "1 on 1 has no passing");
	side = 2;
}

/* where a teammate goes, with the puck and without */
static void together(void)
{
	int i, n, level, steps = 0, close = 0, far, open = 0;
	double gap = 0;

	group = "teammates";
	live(PRO);
	CHECK(G.n == 4 && G.cpu == 2 && G.sk[0].side == YOU && G.sk[1].side == YOU && G.sk[2].side == CPU && G.sk[3].side == CPU, "two a side");
	live(ROOKIE);
	CHECK(G.goalies, "goalies on every level");
	/* with the puck on you, your teammate goes to the other side and keeps away */
	for (n = 0; n < 30; n++) {
		live(PRO);
		G.seed = n * 7919 + 1;
		far = n & 1;
		set(far ? 62 : 22, 60, 42, 70, 30, 20, 54, 20, 0);
		for (i = 0; i < 90; i++) {
			G.pk = G.sk[0].p, G.pk.y -= POS(5);
			G.pv.x = G.pv.y = 0;
			G.control = YOU, G.pass_to = -1;
			G.m[2].fumble = G.m[3].fumble = 9;
			engine_step(&none);
		}
		gap += apart(0, 1);
		open += far ? UX(G.sk[1].p) < 42 : UX(G.sk[1].p) > 42;
	}
	CHECK(gap / 30 > 26, "about 30 apart: %f", gap / 30);
	CHECK(open > 25, "on the far side: %d of 30", open);
	/* the CPU's two each take one of yours */
	live(LEGEND);
	set(20, 60, 64, 60, 30, 20, 54, 20, 0);
	for (i = 0; i < 60; i++) {
		put(&G.sk[0].p, 20, 60), put(&G.sk[1].p, 64, 60), put(&G.pk, 20, 55);
		engine_step(&none);
		if (G.phase != PH_LIVE)
			break;
	}
	CHECK(apart(2, 0) < apart(2, 1) && apart(3, 1) < apart(3, 0), "man to man: %f %f", apart(2, 0), apart(3, 1));
	/* over whole games, teammates don't stand on each other */
	for (level = 0; level < 3; level++)
		for (n = 0; n < 6; n++) {
			struct auto_state a = { 7919u * (n + 1), 0, 0, 0, 0 };

			engine_start(level, 2, 777u * (n + 1));
			while (G.phase != PH_OVER) {
				double tx, ty;
				struct input in = autopilot(&a, &tx, &ty);
				vec tv = { tx * 256, ty * 256 };

				engine_test_target = &tv;
				engine_step(&in);
				if (G.phase == PH_LIVE)
					steps++, close += (apart(0, 1) < 9) + (apart(2, 3) < 9);
			}
			engine_test_target = 0;
		}
	CHECK(close < steps / 8, "%.1f%% of the time too close", 100. * close / steps);
}

/* late in a game: the third, this long left, this score, the puck loose */
static void late(int level, double secs, int you, int cpu)
{
	live(level);
	G.period = 3;
	G.clock = secs * 60;
	G.goals[YOU] = you, G.goals[CPU] = cpu;
}

/* everyone held still and out of the way, the puck on (x, y): only the rule itself goes on */
static void still(double x, double y)
{
	int i;

	for (i = 0; i < G.n; i++) {
		put(&G.sk[i].p, 12 + 12 * i, 30);
		G.sk[i].v.x = G.sk[i].v.y = 0;
	}
	put(&G.pk, x, y);
	G.pv.x = G.pv.y = 0;
	G.still = G.pinned = 0;
	G.pass_to = -1;
	G.touch = G.control = YOU;
}

static struct input bench = { 0, 0, 0, 0, 0, 1 };

/* the empty net: who can, when, and the way back */
static void pulling(void)
{
	static const double when[3][2] = { { 10, 15 }, { 13, 20 }, { 20, 28 } };
	int level, down, i, n, was, got;

	group = side == 1 ? "pulled goalie" : "pulled goalie, 2 on 2";
	/* the CPU: at its level's time, behind by 1 or 2, and not before */
	for (level = side == 1 ? PRO : ROOKIE; level <= LEGEND; level++) {
		for (down = 1; down <= 3; down++) {
			double at = down > 2 ? 0 : when[level][down - 1];

			late(level, 31, 2 + down, 2);
			for (i = 0; i < 31 * 60 - 2 && !G.pulls[CPU] && G.phase == PH_LIVE; i++) {
				still(70, 60);
				engine_step(&none);
			}
			if (down > 2)
				CHECK(!G.pulls[CPU], "level %d: not when it's down 3", level);
			else
				CHECK(G.pulls[CPU] == 1 && fabs(G.clock / 60. - at) < .05, "level %d down %d: at %.2f, not %.0f", level, down, G.clock / 60., at);
		}
		late(level, 5, 2, 2);
		for (i = 0; i < 60; i++)
			still(70, 60), engine_step(&none);
		CHECK(!G.pulls[CPU], "not when it's tied");
		late(level, 5, 3, 2);
		G.period = 2;
		for (i = 0; i < 60; i++)
			still(70, 60), engine_step(&none);
		CHECK(!G.pulls[CPU], "nor in the 2nd");
		late(level, 5, 3, 2);
		for (i = 0; i < 60; i++)
			still(70, 40), engine_step(&none);
		CHECK(!G.pulls[CPU], "nor with the puck loose in its own end");
	}
	/* you: in the last 30 seconds of the third, behind, by any score */
	late(PRO, 30.1, 1, 5);
	CHECK(!can_pull(), "not with more than 30 s left");
	G.clock = 1800;
	CHECK(can_pull(), "at 30 s");
	G.goals[YOU] = 5;
	CHECK(!can_pull(), "not tied");
	G.goals[YOU] = 1, G.period = 4;
	CHECK(!can_pull(), "not in overtime");
	late(PRO, 31, 1, 2);
	still(70, 60);
	engine_step(&bench);
	CHECK(!G.pulls[YOU], "the key does nothing before");
	late(PRO, 25, 1, 2);
	still(70, 60);
	engine_step(&bench);
	CHECK(G.pulls[YOU] == 1 && (G.events & EV_PULLED) && G.net[YOU] == TO_BENCH && !can_pull(), "pulled");
	CHECK(G.n == 2 * side, "nobody on yet");
	for (i = 0; i < 90 && G.net[YOU] != ON_BENCH; i++)
		still(70, 60), engine_step(&none);
	CHECK(i > 45 && i < 75, "about a second to the bench: %d steps", i);
	CHECK(G.n == 2 * side + 1 && G.extra == 2 * side && G.sk[(int)G.extra].side == YOU, "an extra skater");
	CHECK(UX(G.sk[(int)G.extra].p) < 12 && fabs(UY(G.sk[(int)G.extra].p) - 59) < 2, "on from the door");
	/* a shot at your empty net goes in, and brings the goalie back */
	still(42, 80);
	G.pv.y = VEL(100);
	for (i = 0; i < 60 && G.phase == PH_LIVE; i++)
		engine_step(&none);
	CHECK(G.goals[CPU] == 3 && G.into_empty && G.empty[CPU] == 1, "into the empty net");
	CHECK(G.net[YOU] == TO_NET && G.extra >= 0, "the goalie's on the way back");
	while (G.phase == PH_GOAL)
		engine_step(&none);
	CHECK(G.net[YOU] == IN_NET && G.extra < 0 && G.n == 2 * side, "back for the faceoff, and the extra skater's off");
	CHECK(fabs(UX(G.go[YOU].p) - 42) < .1 && fabs(UY(G.go[YOU].p) - 87) < .1, "in the net");
	CHECK(can_pull(), "and it can go again");
	/* lined up for the draw, it can go too: the extra skater has a place */
	engine_step(&bench);
	while (G.phase == PH_FACEOFF)
		engine_step(&none);
	CHECK(G.extra >= 0 && fabs(UX(G.sk[(int)G.extra].p) - 62) < 1 && fabs(UY(G.sk[(int)G.extra].p) - 66) < 1, "lined up: %f %f",
	      UX(G.sk[(int)G.extra].p), UY(G.sk[(int)G.extra].p));
	/* a whistle brings it back too */
	late(PRO, 25, 1, 2);
	still(70, 60);
	engine_step(&bench);
	for (i = 0; i < 90; i++)
		still(70, 60), engine_step(&none);
	G.still = 300;
	engine_step(&none);
	CHECK(G.phase == PH_FACEOFF && G.net[YOU] == IN_NET && G.extra < 0, "a whistle brings it back");
	/* a goalie with the puck in its glove sets it down first */
	late(PRO, 25, 1, 2);
	still(42, 84);
	G.held_by = YOU, G.held_left = 30;
	engine_step(&bench);
	CHECK(G.held_by < 0, "the puck's set down");
	for (i = 0; i < 60; i++)
		engine_step(&none);
	CHECK(hypot(UX(G.pk) - UX(G.go[YOU].p), UY(G.pk) - UY(G.go[YOU].p)) > 3, "and not carried off");
	/* an open net draws long shots from the CPU */
	for (got = n = 0; n < 40; n++) {
		late(PRO, 25, 1, 2);
		G.seed = n * 7919 + 1;
		still(70, 60);
		engine_step(&bench);
		for (i = 0; i < 90; i++)
			still(70, 60), engine_step(&none);
		for (was = 0; was < G.n; was++)
			put(&G.sk[was].p, 10 + 6 * was, 30);
		put(&G.sk[(int)G.cpu].p, 42, 56), put(&G.pk, 42, 61);
		G.control = G.touch = CPU;
		for (i = 0; i < 150 && G.phase == PH_LIVE; i++)
			engine_step(&none);
		got += G.goals[CPU] == 3;
	}
	CHECK(got > 15, "%d of 40 into the open net", got);
}

/* whole late games, the test player pulling whenever it can: who ties it up,
 * and who's scored on */
static void late_games(void)
{
	int level, n, i, pulled = 0, ours = 0, tied = 0, lost = 0, extra = 0;

	group = side == 1 ? "late games" : "late games, 2 on 2";
	for (level = PRO; level <= LEGEND; level++)
		for (n = 0; n < 80; n++) {
			struct auto_state a = { 7919u * (n + 1), 0, 0, 0, 0 };
			const int you = n & 1;		/* (who's behind) */

			late(level, 32, you ? 1 : 2, you ? 2 : 1);
			G.seed = 104729u * (n + 1);
			while (G.phase != PH_OVER && G.period == 3 && G.now < 20000) {
				double tx, ty;
				struct input in = autopilot(&a, &tx, &ty);
				vec tv = { tx * 256, ty * 256 };
				const int had = G.goals[YOU] + G.goals[CPU];

				in.pull = can_pull() && !G.was_pull;
				engine_test_target = &tv;
				engine_step(&in);
				CHECK(G.n == 2 * side + (G.extra >= 0), "the right number on");
				CHECK(!(G.net[YOU] != IN_NET && G.net[CPU] != IN_NET), "never both");
				if (G.goals[YOU] + G.goals[CPU] > had) {
					if (G.into_empty)
						lost++;
					else if (G.goals[YOU] == G.goals[CPU])
						tied++;
				}
				for (i = 0; i < G.n; i++) {
					extra += i == G.extra && has_puck(i);
					if (board_distance(G.sk[i].p.x >> 16, G.sk[i].p.y >> 16) > -FX(3.2)) {
						CHECK(0, "skater %d off the ice at %f %f", i, UX(G.sk[i].p), UY(G.sk[i].p));
						goto out;
					}
				}
			}
out:
			engine_test_target = 0;
			pulled += G.pulls[CPU] > 0, ours += G.pulls[YOU] > 0;
			CHECK(G.period == 4 || G.phase == PH_OVER || G.phase == PH_BREAK, "it ends");
			CHECK(G.net[YOU] == IN_NET && G.net[CPU] == IN_NET && G.extra < 0, "and the goalies are back");
		}
	CHECK(pulled > 50 && ours > 70, "pulled: the CPU %d, you %d", pulled, ours);
	CHECK(tied > 8 && lost > 8, "it's a gamble: %d tied, %d into the empty net", tied, lost);
	CHECK(extra > 2000, "the extra skater plays: %d steps with the puck", extra);
}

/* ---- broken sticks and glass ---- */

/* play on, with the puck alone at (x, y) */
static void again(double x, double y, double vx, double vy)
{
	int i;

	G.phase = PH_LIVE;
	G.clock = PERIOD;
	for (i = 0; i < G.n; i++) {
		G.sk[i].p.x = POS(15), G.sk[i].p.y = POS(40) + i * POS(8);
		G.sk[i].v.x = G.sk[i].v.y = 0;
		G.m[i].fumble = 30, G.m[i].bare = 0;
	}
	G.pass_to = G.held_by = G.timer_by = G.shot_by = -1;
	G.still = G.pinned = G.lift = G.charge = G.was_down = 0;
	G.pk.x = POS(x), G.pk.y = POS(y), G.pv.x = VEL(vx), G.pv.y = VEL(vy);
}

/* a new game, and then again */
static void alone(double x, double y, double vx, double vy)
{
	engine_start(PRO, side, 42);
	while (G.phase != PH_LIVE)
		engine_step(&none);
	again(x, y, vx, vy);
}

/* sticks, panes of glass, and the puck over the glass */
static void broken(void)
{
	static const struct { double x, y; int pane, dx, dy; } at[] = {
		{ 34, 8, 1, 22, 24 }, { 50, 8, 2, 62, 24 }, { 34, 96, 3, 22, 80 }, { 50, 96, 4, 62, 80 },
	};
	int i, k, n, skip, snaps = 0, panes = 0, over = 0;
	const int tries = 20000;

	group = side == 1 ? "sticks and glass" : "sticks and glass, 2 on 2";
	/* a hard shot breaks a stick now and then */
	for (i = 0; i < tries; i++) {
		struct input in = { 0, 0, 1, 0, 0, 0 };

		if (!i)
			alone(42, 54, 0, 0);
		again(42, 54, 0, 0);
		G.seed = 7919u * (i + 1);
		G.m[0].fumble = 0;
		G.sk[0].p.x = POS(42), G.sk[0].p.y = POS(60);
		G.timer_by = 0, G.timer_left = 10;
		engine_step(&in);
		if (G.events & EV_SNAP) {
			snaps++;
			CHECK(G.m[0].bare >= SECS(3.5) - 1 && G.m[0].bare <= SECS(5), "a new one in %d", G.m[0].bare);
			CHECK(!(G.events & EV_SHOT) && hypot(G.pv.x, G.pv.y) < VEL(40), "no shot");
			CHECK(!has_puck(0), "no stick, no puck");
			CHECK(G.bits_left > 0, "it's on the ice");
		} else
			CHECK(G.events & EV_SHOT, "a shot");
	}
	CHECK(fabs(snaps / (double)tries - (side == 1 ? .012 : .006)) < .0025, "%d sticks of %d", snaps, tries);
	/* without one: no poke, the body blocks, and then the new one comes */
	alone(42, 50, 0, 0);
	G.m[0].bare = 20, G.m[0].fumble = 0;
	G.sk[0].p.x = POS(42), G.sk[0].p.y = POS(56.5);
	for (i = n = 0; i < 20; i++) {
		engine_step(&none);
		n += !!(G.events & EV_STICK);
	}
	CHECK(n == 1 && !G.m[0].bare && has_puck(0), "a new stick");
	/* the glass behind the nets, by a hard, high shot */
	for (k = 0; k < 4; k++) {
		const double up = k < 2 ? -1 : 1;

		for (i = n = 0; i < 2000; i++) {
			int t;

			if (!i)
				alone(at[k].x, at[k].y, 0, 0);
			again(at[k].x, at[k].y, 0, up * 120);
			G.pane = 0, G.seed = 7919u * (i + 1);
			G.shot_by = YOU, G.shot_high = i & 1, G.shot_age = 5;
			for (t = 0; t < 8 && G.phase == PH_LIVE; t++)
				engine_step(&none);
			if (G.phase == PH_LIVE)
				continue;
			CHECK(G.shot_high && G.phase == PH_REPAIR && G.pane == at[k].pane, "pane %d, not %d", G.pane, at[k].pane);
			CHECK(G.dot.x == at[k].dx * 256 && G.dot.y == at[k].dy * 256, "the face-off's at the nearest dot");
			n++;
		}
		CHECK(fabs(n / 1000. - (side == 1 ? .16 : .09)) < .04, "pane %d broke %d of 1000", k + 1, n);
		panes += n;
		/* mended, or skipped and left: then a puck goes through */
		for (skip = 0; skip < 2; skip++) {
			struct input in = { 0, 0, 0, 0, 0, 0 };

			alone(at[k].x, at[k].y, 0, up * 100);
			G.phase = PH_REPAIR, G.left = REPAIR, G.crew = 0, G.pane = at[k].pane;
			G.dot.x = at[k].dx * 256, G.dot.y = at[k].dy * 256;
			for (i = 0; i < 600 && G.phase == PH_REPAIR; i++) {
				in.shoot = skip && i == 100;
				engine_step(&in);
			}
			CHECK(i == (skip ? 101 : REPAIR), "the crew took %d", i);
			CHECK(G.phase == PH_FACEOFF && G.pane == (skip ? at[k].pane : 0), "pane %d is left", G.pane);
			for (i = 0; i < 100 && G.phase == PH_FACEOFF; i++)
				engine_step(&none);
			CHECK(fabs(UX(G.pk) - at[k].dx) < .1 && fabs(UY(G.pk) - at[k].dy) < .1, "the puck's at the dot");
			for (i = 0; i < G.n; i++)
				CHECK(board_distance(G.sk[i].p.x >> 16, G.sk[i].p.y >> 16) < -FX(3.4), "skater %d lines up on the ice", i);
			CHECK(fabs(UY(G.sk[0].p) - at[k].dy - 10) < .5 && fabs(UY(G.sk[G.cpu].p) - at[k].dy + 10) < .5, "over the dot");
			if (!skip)
				continue;
			again(at[k].x, at[k].y, 0, up * 50);
			for (i = 0; i < 20 && G.phase == PH_LIVE; i++)
				engine_step(&none);
			CHECK(G.phase == PH_FACEOFF && G.out == OUT_GAP && (G.events & EV_OUT), "out through the gap");
		}
	}
	CHECK(panes > 200, "%d panes", panes);
	n = 0;
	/* over the glass: only up off the ice, and rarely */
	for (i = 0; i < 40000; i++) {
		if (!i)
			alone(12, 14, 0, 0);
		again(10, 14, -85, 0);
		G.seed = 7919u * (i + 1);
		G.lift = i & 1 ? 20 : 0, G.out = 0;
		engine_step(&none), engine_step(&none), engine_step(&none), engine_step(&none), engine_step(&none);
		if (G.phase != PH_LIVE)
			over++, n = i & 1 && G.out == OUT_OVER ? n : -1;
	}
	CHECK(n >= 0, "only a puck in the air");
	CHECK(over > 30 && over < 95, "%d of 20000 over the glass", over);
	/* a broken pane is mended at the next long break, and not in a skipped one */
	for (k = 0; k < 2; k++) {
		alone(42, 52, 0, 0);
		G.pane = 2, G.clock = 1;
		engine_step(&none);
		CHECK(G.phase == PH_BREAK && G.pane == 2, "a break");
		if (k)
			G.left = 1;
		while (G.phase == PH_BREAK)
			engine_step(&none);
		CHECK(G.period == 2 && G.pane == (k ? 2 : 0) && G.dot.x == FX(42), "pane %d after it", G.pane);
	}
}

/* ---- the shootout ---- */

/* to your try, or the CPU's */
static void try_it(int level, int you)
{
	engine_start(level, 0, 42);
	while (!(G.phase == PH_ATTEMPT && G.so_you == you) && G.now < 2000)
		engine_step(&none);
}

/* 6 to 7, your side first, and number 67 scored it: a longer stop */
static void six_seven(void)
{
	static const struct { int you, cpu, who, wears; } tries[] = {
		{ 5, 7, 1, 1 }, { 5, 7, 0, 1 }, { 5, 7, 1, -1 }, { 6, 7, 1, 1 }, { 5, 6, 1, 1 },
	};
	int i;

	group = "6-7";
	for (i = 0; i < 5; i++) {
		live(PRO);
		set(20, 60, 64, 60, 30, 90, 54, 90, 0);
		CHECK(G.wears_67 == -1, "nobody does, unless it's said");
		G.goals[YOU] = tries[i].you, G.goals[CPU] = tries[i].cpu, G.wears_67 = tries[i].wears;
		G.net[CPU] = ON_BENCH;
		G.latest[YOU] = tries[i].who;
		put(&G.pk, 42, 16);
		G.pv.y = -VEL(60);
		while (G.phase == PH_LIVE && G.now < 2000)
			engine_step(&none);
		CHECK(G.phase == PH_GOAL && G.six_seven == !i && G.left == (i ? SECS(2.8) : SECS(4.6)),
		      "%d: phase %d, %d, %d steps", i, G.phase, G.six_seven, G.left);
	}
}

/* places past the edge of the ice. A place is 16 bits, up to 127.99 units, and
 * the sums for where something will be can go past that: it must not come out
 * on the other side */
static void far_off(void)
{
	static const struct input right = { 1, 0, 0, 0, 0, 0 };
	int way, k, i;

	group = "far off";
	for (way = -1; way <= 1; way += 2)
		for (k = 0; k < 2; k++) {
			/* a shot that'd cross far to one side: their goalie goes that way, and yours */
			live(PRO);
			put(&G.pk, 42 + way * 10, k ? 50 : 54);
			for (i = 1; i < G.n; i++)
				put(&G.sk[i].p, 42, k ? 20 : 84);
			put(&G.sk[0].p, 42, k ? 24 : 80);
			G.pv.x = way * VEL(120), G.pv.y = k ? VEL(42) : -VEL(42);
			G.shot_by = -1;
			G.go[CPU].timer = G.go[YOU].timer = 0;
			G.m[0].think = 0;
			engine_step(&none);
			if (side > 1)
				G.go[CPU].timer = G.go[YOU].timer = 0, engine_step(&none);
			CHECK(G.go[k ? YOU : CPU].t.x == FX(42) + way * FX(4), "goalie %d, %d: %f", k, way, G.go[k ? YOU : CPU].t.x / 256.);
		}
	if (side == 1) {
		/* the same in a shootout */
		for (way = -1; way <= 1; way += 2) {
			try_it(PRO, 1);
			G.so_shot = 1;
			put(&G.pk, 42 + way * 10, 60);
			G.pv.x = way * VEL(125), G.pv.y = -VEL(40);
			G.go[CPU].timer = 0;
			engine_step(&none);
			CHECK(G.go[CPU].t.x == FX(42) + way * FX(5), "in a shootout, %d: %f", way, G.go[CPU].t.x / 256.);
		}
		return;
	}
	/* your teammate, close by you in a corner, isn't sent to the other end */
	for (k = 0; k < 400; k++) {
		const double x = 60 + k % 20, y = 84 + k / 20 * .8;

		live(PRO);
		set(x, y, x + (k % 3) - .5, y + 4, 30, 20, 54, 20, 0);
		G.control = YOU;
		for (i = 0; i < 6; i++) {
			G.m[2].fumble = G.m[3].fumble = 9;
			engine_step(&right);
			if (UY(G.sk[1].p) > 80 && UX(G.sk[1].p) > 50)
				CHECK(G.sk[1].t.y > FX(40) && G.sk[1].t.x > 0, "teammate from %f %f to %f %f",
				      UX(G.sk[1].p), UY(G.sk[1].p), G.sk[1].t.x / 256., G.sk[1].t.y / 256.);
		}
	}
}

/* the tries, one thing at a time */
static void shootout(void)
{
	static const struct { i8 dx, dy; double x; } aims[] = { { -1, 0, 37.6 }, { 1, 0, 46.4 }, { 0, 0, 42 } };
	int i, held, level, goal;
	double y, x;

	group = "shootout";
	engine_start(PRO, 0, 42);
	CHECK(G.so == 1 && G.phase == PH_READY && G.so_you && G.n == 1 && G.period == SHOOTOUT, "you shoot first");
	CHECK(G.net[CPU] == IN_NET && G.net[YOU] == ON_BENCH, "at their goalie");
	try_it(PRO, 1);
	y = UY(G.sk[0].p);
	CHECK(fabs(y - 58) < .5, "from center ice: %f", y);
	for (i = 0; i < 60; i++)
		engine_step(&none);
	CHECK(y - UY(G.sk[0].p) > 10 && y - UY(G.sk[0].p) < 15, "you drift in by yourself: %f", y - UY(G.sk[0].p));
	CHECK(fabs(UX(G.pk) - UX(G.sk[0].p) - 3.2) < .1, "with the puck");
	for (i = 0; i < 600 && !G.so_shot; i++)
		engine_step(&none);
	CHECK(G.so_shot && UY(G.sk[0].p) < 25, "and at the net it goes by itself");
	/* the way you're steering is the corner it goes for */
	for (i = 0; i < 3; i++)
		for (held = 1; held <= 40; held += 39) {
			struct input in = { aims[i].dx, 0, 1, 0, 0, 0 };
			int k;

			try_it(PRO, 1);
			for (k = 0; k < held; k++)
				engine_step(&in);
			CHECK(!G.so_shot, "winding up");
			in.shoot = 0;
			engine_step(&in);
			CHECK(G.so_shot && (G.events & EV_SHOT), "let go, it's off");
			x = UX(G.pk) + (double)G.pv.x / G.pv.y * (13 - UY(G.pk));
			CHECK(fabs(x - aims[i].x) < .7, "aimed at %f, not %f", x, aims[i].x);
			y = hypot(G.pv.x, G.pv.y) * 60 / 4096;
			CHECK(fabs(y - (held > 30 ? 134 : 132)) < 2, "at %f", y);
		}
	/* in goal, the arrows move your goalie, and no farther than its crease */
	try_it(PRO, 0);
	CHECK(G.sk[0].side == CPU && G.net[YOU] == IN_NET && G.net[CPU] == ON_BENCH, "then you're in goal");
	for (i = 0; i < 20; i++) {
		struct input in = { 1, 0, 0, 0, 0, 0 };
		engine_step(&in);
	}
	CHECK(UX(G.go[YOU].p) > 46 && UX(G.go[YOU].p) < 47.1, "over to the right: %f", UX(G.go[YOU].p));
	/* whole ones */
	for (level = 0; level < 3; level++)
		for (i = 0; i < 300; i++) {
			int n, tries = 0, fresh = 1;

			engine_start(level, 0, 7919u * (i + 1));
			while (G.phase != PH_OVER && G.now < 60 * 600) {
				struct input in = { (i >> 1) % 3 - 1, 0, G.now >> 3 & 1, 0, 0, 0 };

				goal = G.so_goals[YOU] + G.so_goals[CPU];
				engine_step(&in);
				if (G.so_goals[YOU] + G.so_goals[CPU] > goal)
					CHECK(fabs(UX(G.pk) - 42) < 6 && (G.so_you ? UY(G.pk) < 13 : UY(G.pk) > 91), "in the net: %f %f", UX(G.pk), UY(G.pk));
				if (board_distance(G.pk.x >> 16, G.pk.y >> 16) > -FX(1.3) || board_distance(G.sk[0].p.x >> 16, G.sk[0].p.y >> 16) > -FX(3.2)) {
					CHECK(0, "off the ice");
					break;
				}
				if (G.phase == PH_TRIED && fresh) {
					tries++;
					CHECK(G.so_taken[YOU] + G.so_taken[CPU] == tries, "counted");
				}
				fresh = G.phase != PH_TRIED;
			}
			n = G.so_taken[YOU];
			CHECK(G.phase == PH_OVER && G.winner >= 0 && G.so_goals[G.winner] > G.so_goals[!G.winner], "someone wins");
			CHECK(n >= 3 && n - G.so_taken[CPU] >= 0 && n - G.so_taken[CPU] <= 1, "%d tries and %d", n, G.so_taken[CPU]);
			CHECK(n <= ROUNDS || n == G.so_taken[CPU], "sudden death in whole rounds");
			CHECK(G.goals[YOU] == G.so_goals[YOU] && G.goals[CPU] == G.so_goals[CPU], "on the scoreboard");
		}
}

/* as often as in Bit Rink's own (tests/README.md), by the same test player */
static void shootout_scores(void)
{
	static const double want[3][2] = { { 58.1, 13.8 }, { 30.3, 49.4 }, { 22.2, 56.6 } };
	int level, i;

	group = "shootout scores";
	for (level = 0; level < 3; level++) {
		int taken[2] = { 0, 0 }, in[2] = { 0, 0 }, won = 0;

		for (i = 0; i < 1500; i++) {
			struct so_player p = { 7919u * (i + 1), 0, 0, 0, 0, 0, -1 };

			engine_start(level, 0, 2654435761u * (i + 1));
			while (G.phase != PH_OVER)
				so_play(&p), engine_step(&none);
			taken[0] += G.so_taken[0], taken[1] += G.so_taken[1];
			in[0] += G.so_goals[0], in[1] += G.so_goals[1];
			won += G.winner == YOU;
		}
		shootout_test = 0;
		for (i = 0; i < 2; i++) {
			double pc = 100. * in[i] / taken[i];

			printf("shootout level %d, %s: %.1f%% go in (Bit Rink %.1f%%)%s", level, i ? "the CPU" : "you", pc, want[level][i], i ? "" : "\n");
			CHECK(fabs(pc - want[level][i]) < 4, "%.1f%%, not %.1f%%", pc, want[level][i]);
		}
		printf(", you win %.1f%%\n", won / 15.);
	}
}

int main(void)
{
	maths();
	shapes();
	goals();
	skating();
	shots();
	saves();
	far_off();
	whole_games();
	same_again();
	box_score();
	pulling();
	late_games();
	broken();
	shootout();
	shootout_scores();
	side = 2;
	passing();
	together();
	six_seven();
	far_off();
	whole_games();
	same_again();
	pulling();
	late_games();
	broken();
	return checked("rules");
}
