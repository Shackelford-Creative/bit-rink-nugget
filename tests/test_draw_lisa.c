/* SPDX-License-Identifier: GPL-2.0-only */
/* test_draw_lisa.c: what's different in the drawing on the Lisa: one page, a
 * part of a wider screen, and a rink kept to one side by itself */
#include "check.h"
#include "fakeplat.h"
#include "../src/paint.h"

#define MAX(a, b)	((a) > (b) ? (a) : (b))
#define MIN(a, b)	((a) < (b) ? (a) : (b))

static int side = 1;		/* skaters a side, or 0 for a shootout */

static void fresh(void)
{
	draw_sides(!(G.period & 1));
	draw_pane();
	draw_page(0);
}

static void start(int level)
{
	engine_start(level, side, 5);
	draw_rink();
	fresh();
}

/* the screen as it is now, a bit at a time, is what it is drawn from nothing. (From then on it goes on
 * from that) */
static int clean(void)
{
	static unsigned char had[PAGE];

	memcpy(had, plat_page(0), PAGE);
	draw_rink();
	fresh();
	draw_game(0);
	return !memcmp(had, plat_page(0), PAGE);
}

/* whatever was in the window before, a game covers all of it */
static void covers(void)
{
	static unsigned char had[PAGE];
	int y;

	group = "covers the window";
	start(PRO);
	memcpy(had, plat_page(0), PAGE);
	for (y = 0; y < SH; y++)
		memset(plat_page(0) + y * STRIDE, 0x5a, SW / 8);
	start(PRO);
	CHECK(!memcmp(had, plat_page(0), PAGE), "nothing of the menu is left");
}

/* every kind of moment in whole games; tied: from the last second of a tied overtime */
static void no_trails(int tied)
{
	int level, i, k, bad = 0, seen = 0, phase = -1;

	group = tied ? "trails, tiebreaker" : !side ? "trails, shootout" : side == 1 ? "trails" : "trails, 2 on 2";
	for (level = ROOKIE; level <= LEGEND; level++) {
		u32 r = 77 + level;
		int period, pane;

		start(level);
		if (tied)
			G.period = OVERTIME, G.clock = SECS(1), fresh();
		period = G.period, pane = G.pane;
		for (i = 0; i < 9000 && G.phase != PH_OVER; i++) {
			struct input in = { rnd(&r) % 3 - 1, rnd(&r) % 3 - 1, (i >> 2) & 1, (i >> 5) & 1, (i >> 7) & 1, (i >> 4) & 1 };

			if (i & 15)
				in.dx = G.pk.x > G.sk[0].p.x ? 1 : -1, in.dy = G.pk.y > G.sk[0].p.y ? 1 : -1;
			for (k = 0; k < 1 + i % 5; k++)
				engine_step(&in);
			if (G.period != period || G.pane != pane)
				period = G.period, pane = G.pane, fresh();
			draw_game(0);
			if (G.phase == phase && i % 23)
				continue;
			phase = G.phase, seen |= 1 << phase;
			if (!clean() && !bad++)
				printf("first at level %d, frame %d, phase %d\n", level, i, phase);
		}
	}
	CHECK(!bad, "%d frames were not what a clean drawing is", bad);
	CHECK(side && !tied ? (seen & 31) == 31 : seen >> PH_OVER == 15, "every kind of moment came up: %x", seen);
	CHECK(inside(), "drew outside the window");
}

/* everyone all over the ice and along every edge */
static void everywhere(void)
{
	int i, k, end, bad = 0;

	group = "everywhere";
	start(PRO);
	for (end = 0; end < 2; end++) {
		G.period = 1 + end;
		G.phase = PH_LIVE;
		fresh();
		for (i = 0; i < 4000; i++) {
			const int x = i % 84, y = i * 7 % 104;

			for (k = 0; k < G.n; k++) {
				G.sk[k].p.x = POS(k & 1 ? R_LEFT + R_RIGHT - MAX(R_LEFT, MIN(R_RIGHT, x)) : MAX(R_LEFT, MIN(R_RIGHT, x))) + i * 65536 % POS(1);
				G.sk[k].p.y = POS(MAX(R_TOP, MIN(R_BOTTOM, y)));
			}
			G.m[i % G.n].bare = i & 32;
			G.call = i & 64;
			G.pk = G.sk[0].p;
			draw_game(0);
			if (!(i % 3))
				bad += !clean();
		}
		G.m[0].bare = 0;
	}
	CHECK(!bad, "%d were not what a clean drawing is", bad);
	CHECK(inside(), "drew outside the window");
}

/* the goalie off, and the key for it on the screen and off again; the glass; sticks */
static void extras(void)
{
	int i, end, bad = 0, hint = 0, stands;

	group = "extras";
	for (end = 0; end < 2; end++) {
		struct input in = { 0, 0, 0, 0, 0, 0 };

		start(PRO);
		stands = ink(0, 388, 182, 506, 210);
		while (G.phase != PH_LIVE)
			in.shoot = G.now >> 2 & 1, engine_step(&in);
		in.shoot = 0;
		G.period = 3 + end, G.clock = 700, G.goals[YOU] = 2, G.goals[CPU] = 3;
		fresh();
		for (i = 0; i < 1400; i++) {
			in.pull = i > 30 && i < 40;
			in.dx = (i >> 5) % 3 - 1, in.dy = (i >> 6) % 3 - 1;
			if (i % 400 == 200)
				G.m[i / 400 % G.n].bare = 200, G.bits_left = 150, G.bits = G.sk[0].p;
			if (i % 400 == 300)
				G.pane = 1 + (i / 400 + end * 2) % 4, fresh();
			else {
				const int n = G.pane * 8 + G.period;

				engine_step(&in), engine_step(&in);
				if (n != G.pane * 8 + G.period)
					fresh();
			}
			draw_game(0);
			if (can_pull())
				hint++;
			if (i % 7 == 0)
				bad += !clean();
		}
		G.goals[YOU] = 9, G.clock = PERIOD;
		draw_game(0);
		CHECK(!can_pull() && ink(0, 388, 182, 506, 210) == stands, "the stands are back where the G key was");
	}
	CHECK(hint > 10, "the G key was there: %d", hint);
	CHECK(!bad, "%d pictures were not what a clean drawing is", bad);
	CHECK(inside(), "drew outside the window");
}

/* the menu: a row at a time is the same as all of it; and the box score and speed test fit */
static void screens(void)
{
	static unsigned char want[PAGE];
	int t, i;

	group = "screens";
	for (t = 0; t < TEAMS; t++) {
		pick.row = t & 3, pick.team[0] = t, pick.team[1] = (t + 5) % TEAMS, pick.side = t % 3, pick.level = t / 3 % 3;
		draw_menu(1);
		memcpy(want, plat_page(0), PAGE);
		pick.row = 0, pick.team[0] = 1, pick.team[1] = 2, pick.side = 2, pick.level = 0;
		draw_menu(1);
		pick.row = t & 3, pick.team[0] = t, pick.team[1] = (t + 5) % TEAMS, pick.side = t % 3, pick.level = t / 3 % 3;
		for (i = 0; i < ROWS_N; i++)
			draw_choices(i);
		CHECK(!memcmp(want, plat_page(0), PAGE), "%s: a row at a time is the same", teams[t].name);
	}
	pick.team[0] = 1, pick.team[1] = 2, pick.side = 2;
	for (i = 0; i < 4; i++) {
		start(PRO);
		G.winner = YOU, G.goals[0] = 12, G.by[0] = 12, G.by[NSKATERS] = 3, G.by[NSKATERS - 1] = 1, G.so = i == 3 ? 1 : i;
		draw_game(0);
		draw_box(i & 1);
		/* (white lines: the frame, two rows for the Mac's three, all the way round) */
		CHECK(!ink(0, 60, 17, 452, 18) && !ink(0, 60, 210, 452, 211) && ink(0, 64, 20, 448, 21) == 384, "its frame");
	}
	draw_speed(151, 273);
	CHECK(inside(), "drew outside the window");
}

/* the two halves of the ice are alike, and a circle is as round as the pixels let it be */
static void shape(void)
{
	int x, y, d = 0, w, h;

	group = "shape";
	start(PRO);
	for (y = 24; y < 204; y += 2)
		for (x = 148; x < 240; x += 2)
			d += abs(ink(0, x, y, x + 2, y + 2) - ink(0, 510 - x, y, 512 - x, y + 2)) > 1;
	CHECK(d == 0, "the left is the right's mirror: %d places differ", d);
	for (w = 0; !black(0, 256 + 60 * 0 + 12 + w, 110); w++)
		;
	for (h = 0; !black(0, 262, 114 + 10 + h); h++)
		;
	w += 12, h += 10;		/* (the middle circle, from its middle) */
	CHECK(abs(w * 2 - h * 3) <= 4, "%d pixels across is as long as %d down", w, h);
}

int main(void)
{
	unsigned long all = 0;
	int i;

	group = "memory";
	guard_pages();
	CHECK(draw_open(), "opens");
	for (i = 0; i < nblocks; i++) {
		all += blocks[i].n;
		CHECK(blocks[i].n <= 32768, "a block of %lu", blocks[i].n);
	}
	CHECK(all <= 28 * 1024, "28 KB at the start: %lu", all);
	screens();
	shape();
	covers();
	no_trails(0);
	everywhere();
	extras();
	side = 0;
	no_trails(0);
	side = 2;
	no_trails(1);
	no_trails(0);
	everywhere();
	extras();
	return checked("the Lisa's drawing");
}
