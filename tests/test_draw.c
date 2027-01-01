/* SPDX-License-Identifier: GPL-2.0-only */
/* test_draw.c: the drawing's tests, on a made-up machine */
#include "check.h"
#include "fakeplat.h"

#define MIN(a, b)	((a) < (b) ? (a) : (b))
#define MAX(a, b)	((a) > (b) ? (a) : (b))

/* both pages from nothing, as they are at the start of a period */
static void fresh(void)
{
	draw_sides(!(G.period & 1));
	draw_pane();
	draw_page(0);
	draw_page(1);
}

static int side = 1;	/* skaters a side, or 0 for a shootout */

static void start(int level)
{
	engine_start(level, side, 5);
	draw_rink();
	fresh();
}

static void menu_screen(void)
{
	static unsigned char want[PAGE];
	int level, i, n;

	group = "menu";
	for (n = 0; n <= 2; n++)
		for (level = ROOKIE; level <= LEGEND; level++) {
			draw_menu(n, level);
			CHECK(!memcmp(plat_page(0), plat_page(1), PAGE), "both pages the same");
			/* (the one picked is white, just inside its frame) */
			for (i = 0; i < 3; i++) {
				int b = ink(0, 114 + i * 98, 190, 200 + i * 98, 193);

				CHECK(i == level ? b == 0 : b == 86 * 3, "level %d, box %d: %d", level, i, b);
			}
			for (i = 0; i <= 2; i++) {
				int x = i == 2 ? 261 : 114, y = i ? 126 : 155, b = ink(0, x, y, x + 136, y + 3);

				CHECK(i == n ? b == 0 : b == 136 * 3, "%d a side, box %d: %d", n, i, b);
			}
		}
	memcpy(want, plat_page(0), PAGE);
	draw_menu(1, ROOKIE);
	draw_choices(2, LEGEND);
	CHECK(!memcmp(want, plat_page(0), PAGE), "changing the choices is the same as drawing it all");
	CHECK(inside(), "drew off the page");
}

static void rink_shape(void)
{
	int x, y, d = 0;

	group = "rink";
	start(PRO);
	CHECK(black(0, 256, 171) && !black(0, 256, 160), "the dot in the middle of the ice");
	CHECK(black(0, 180, 171), "the red line");
	/* (by blocks of 2 x 2: the dot patterns are only alike on both sides that way) */
	for (y = 36; y < 306; y += 2)
		for (x = 148; x < 240; x += 2)
			d += abs(ink(0, x, y, x + 2, y + 2) - ink(0, 510 - x, y, 512 - x, y + 2)) > 1;
	CHECK(d == 0, "the left is the right's mirror: %d places differ", d);
	CHECK(inside(), "drew off the page");
}

/* what's put back and drawn a bit at a time must be what a clean drawing is:
 * any trail, missed corner or stale number shows here */
/* tied: from the last second of a tied overtime, so into the shootout */
static void no_trails(int tied)
{
	int level, i, bad = 0, seen = 0, phase = -1, called = 0;

	group = tied ? "trails, tiebreaker" : !side ? "trails, shootout" : side == 1 ? "trails" : "trails, 2 on 2";
	for (level = ROOKIE; level <= LEGEND; level++) {
		static unsigned char kept[PAGE];
		int period, pane, pg = 0;
		u32 r = 77 + level;

		start(level);
		if (tied)
			G.period = OVERTIME, G.clock = SECS(1), fresh();
		period = G.period, pane = G.pane;
		for (i = 0; i < 9000 && G.phase != PH_OVER; i++) {
			struct input in = { rnd(&r) % 3 - 1, rnd(&r) % 3 - 1, (i >> 2) & 1, (i >> 5) & 1, (i >> 7) & 1, (i >> 4) & 1 };
			int n = 1 + (i % 3), k;

			if ((i & 15) > 0)
				in.dx = G.pk.x > G.sk[0].p.x ? 1 : -1, in.dy = G.pk.y > G.sk[0].p.y ? 1 : -1;
			for (k = 0; k < n; k++)
				engine_step(&in);
			if (G.period != period || G.pane != pane)
				period = G.period, pane = G.pane, fresh();
			pg ^= 1;
			called += G.call > 0;
			draw_game(pg);
			if (G.phase == phase && i % 23)
				continue;
			phase = G.phase;
			seen |= 1 << phase;
			/* the same moment, on the other page, from nothing */
			memcpy(kept, plat_page(pg ^ 1), PAGE);
			draw_page(pg ^ 1);
			draw_game(pg ^ 1);
			if (memcmp(plat_page(0), plat_page(1), PAGE) && !bad++)
				printf("first at level %d, frame %d, phase %d\n", level, i, phase);
		}
	}
	CHECK(!bad, "%d frames were not what a clean drawing is", bad);
	draw_game(0);
	CHECK(side < 2 ? !called : tied || called > 100, "calling for the puck: %d", called);
	CHECK(side && !tied ? (seen & 31) == 31 : seen >> PH_OVER == 15, "every kind of moment came up: %x", seen);
	CHECK(inside(), "drew off the page");
}

/* everyone in every corner, at every pixel's shift */
static void everywhere(void)
{
	int i, k, end;

	group = "everywhere";
	start(PRO);
	for (end = 0; end < 2; end++) {
		G.period = 1 + end;
		fresh();
		for (i = 0; i < 4000; i++) {
			int x = i % 84, y = i * 7 % 104;

			for (k = 0; k < G.n; k++) {
				G.sk[k].p.x = (k & 1 ? R_LEFT + R_RIGHT - MAX(R_LEFT, MIN(R_RIGHT, x)) : MAX(R_LEFT, MIN(R_RIGHT, x))) * (1 << 24) + i * 65536 % (1 << 24);
				G.sk[k].p.y = MAX(R_TOP, MIN(R_BOTTOM, y)) * (1 << 24);
			}
			G.call = i & 64;
			G.pk = G.sk[0].p;
			draw_game(i & 1);
		}
		draw_page(0), draw_page(1);
		draw_game(0), draw_game(1);
		CHECK(!memcmp(plat_page(0), plat_page(1), PAGE), "the pages agree");
	}
	CHECK(inside(), "drew off the page");
}

/* you're the solid one, and where the rules say you are */
/* a picture looks the same whichever pixel it starts at */
static void shifts(void)
{
	static u8 first[46][48];
	int i, x, y, bad = 0, black = 0;

	group = "shifts";
	start(PRO);
	G.phase = PH_LIVE;
	fresh();
	for (i = 0; i < 20; i++) {
		G.sk[YOU].p.x = POS(15) + i * (POS(1) / 3) + 65536, G.sk[YOU].p.y = POS(53);
		G.sk[CPU].p.x = POS(70), G.sk[CPU].p.y = POS(70);
		G.pk.x = POS(70), G.pk.y = POS(50);
		draw_game(i & 1);
		for (y = 0; y < 46; y++)
			for (x = 0; x < 48; x++) {
				int at = 130 + 45 + i - 22 + x, v = plat_page(i & 1)[(132 + y) * 64 + (at >> 3)] >> (7 - (at & 7)) & 1;

				if (!i)
					first[y][x] = v, black += v;
				else
					bad += v != first[y][x];
			}
	}
	CHECK(black > 400, "a player's there: %d", black);
	CHECK(!bad, "%d pixels differ", bad);
}

static void places(void)
{
	int period;

	group = "places";
	for (period = 1; period <= 4; period++) {
		int x, y, you, cpu;

		start(PRO);
		G.phase = PH_LIVE;
		G.period = period;
		fresh();
		G.sk[YOU].p.x = POS(20), G.sk[YOU].p.y = POS(70);
		G.sk[CPU].p.x = POS(64), G.sk[CPU].p.y = POS(70);
		G.pk.x = POS(42), G.pk.y = POS(44);
		draw_game(0);
		/* (the far side of the rink, when the ends are switched) */
		x = period & 1 ? 20 : 84 - 20, y = period & 1 ? 70 : 104 - 70;
		you = ink(0, 130 + x * 3 - 12, 15 + y * 3 - 30, 130 + x * 3 + 12, 15 + y * 3);
		cpu = ink(0, 130 + (84 - x) * 3 - 12, 15 + y * 3 - 30, 130 + (84 - x) * 3 + 12, 15 + y * 3);
		CHECK(you > cpu + 100, "period %d: you %d, the CPU %d", period, you, cpu);
		CHECK(ink(0, 250, 15 + (period & 1 ? 44 : 60) * 3 - 3, 262, 15 + (period & 1 ? 44 : 60) * 3 + 4) >= 8, "period %d: the puck", period);
	}
}

/* in 2-on-2, which one's you: under the arrow, or the HEY! while you call */
static void marker(void)
{
	int period;

	group = "arrow";
	for (period = 1; period <= 2; period++) {
		int x, y, arrow, mate, hey;

		start(PRO);
		G.phase = PH_LIVE;
		G.period = period;
		fresh();
		G.sk[0].p.x = POS(20), G.sk[1].p.x = POS(64), G.sk[2].p.x = POS(30), G.sk[3].p.x = POS(50);
		G.sk[0].p.y = G.sk[1].p.y = POS(58);	/* (off the lines) */
		G.sk[2].p.y = G.sk[3].p.y = POS(85);
		G.pk.x = POS(42), G.pk.y = POS(25);
		draw_game(0);
		x = 130 + (period & 1 ? 20 : 64) * 3, y = 15 + (period & 1 ? 58 : 46) * 3 + 6 - 50;
		arrow = ink(0, x - 14, y, x + 14, y + 9);
		mate = ink(0, SW - x - 14, y, SW - x + 14, y + 9);
		CHECK(arrow >= 30 && !mate, "period %d: over you %d, and not your teammate %d", period, arrow, mate);
		G.call = 60;
		draw_game(0);
		hey = ink(0, x - 14, y - 4, x + 14, y + 9);
		CHECK(hey > arrow + 40, "period %d: HEY! %d", period, hey);
		G.call = 0;
		draw_game(0);
		CHECK(ink(0, x - 14, y, x + 14, y + 9) == arrow, "and the arrow again");
	}
}

/* a goalie off to the bench, an extra skater on, and all back again */
static void bench(void)
{
	int i, k, end, who, hint, bad = 0;

	group = "pulled goalie";
	for (end = 0; end < 2; end++)
		for (who = 0; who < 2; who++) {
			static unsigned char was_page[PAGE];
			struct input in = { 0, 0, 0, 0, 0, 0 };

			start(PRO);
			while (G.phase != PH_LIVE)
				in.shoot = G.now >> 2 & 1, engine_step(&in);
			in.shoot = 0;
			G.period = 3, G.clock = 700, G.goals[who] = 2, G.goals[!who] = 3;
			draw_sides(end), draw_page(0), draw_page(1);
			draw_game(0), draw_game(1);
			hint = ink(0, 399, 281, 495, 292);	/* (black letters on white) */
			CHECK(who == YOU ? hint < 60 : hint > 800, "the G key shows only when you can: %d", hint);
			in.pull = 1;
			for (i = 0; i < 400; i++) {
				if (i == 300 && G.phase == PH_LIVE)
					G.still = 300;		/* (a whistle) */
				if (i < 90)
					G.pk.x = POS(70), G.pk.y = POS(60), G.pv.x = G.pv.y = 0, G.still = 0;
				engine_step(&in);
				draw_game(i & 1);
				if (i == 80)
					CHECK(G.pulls[who] && G.extra >= 0 && ink(0, 388, 272, 506, 314) != 0, "off, and one more on");
				k = i & 1;
				memcpy(was_page, plat_page(!k), PAGE);
				draw_page(!k);
				draw_game(!k);
				if (memcmp(plat_page(0), plat_page(1), PAGE) && !bad++)
					printf("first at end %d, side %d, step %d\n", end, who, i);
				memcpy(plat_page(!k), was_page, PAGE);
				/* (and its notes: the page is drawn again clean, now and then) */
				draw_page(!k), draw_game(!k);
			}
			CHECK(G.extra < 0 || G.pulls[who] > 1 || G.phase == PH_LIVE || G.phase == PH_GOAL, "back after the whistle");
		}
	CHECK(!bad, "%d pictures were not what a clean drawing is", bad);
	CHECK(inside(), "drew off the page");
}

/* broken sticks and glass, and the puck in the crowd: each put back just as it was */
static void broken(void)
{
	static unsigned char whole[PAGE], gap[PAGE];
	int pane, end, i, n, bad = 0, seen = 0;

	group = "sticks and glass";
	start(PRO);
	for (end = 0; end < 2; end++) {
		G.period = 1 + end, G.pane = 0, fresh();
		memcpy(whole, plat_page(0), PAGE);
		for (pane = 1; pane <= 4; pane++) {
			const int top = (pane < 3) != end, right = (pane & 1) == end, x = 130 + (right ? 133 : 89), y = top ? 18 : 312;

			G.pane = pane, fresh();
			memcpy(gap, plat_page(0), PAGE);
			for (i = n = 0; i < PAGE; i++)
				n += gap[i] != whole[i];
			CHECK(n > 20 && n < 60, "end %d, pane %d: %d bytes", end, pane, n);
			CHECK(ink(0, x, y, x + 30, y + 12) > 190, "end %d, pane %d: a hole there", end, pane);
			G.pane = 0, fresh();
			CHECK(!memcmp(whole, plat_page(0), PAGE), "mended");
		}
	}
	/* everything there is to draw, a step at a time, against a clean page */
	for (end = 0; end < 2; end++) {
		struct input in = { 0, 0, 0, 0, 0, 0 };

		start(PRO);
		G.period = 1 + end, G.phase = PH_LIVE, fresh();
		for (i = 0; i < 1500; i++) {
			if (i % 700 == 5) {
				n = i / 700 + end;
				G.m[n % G.n].bare = 200, G.bits_left = 150, G.bits = G.sk[n % G.n].p;
				if (n & 1)
					G.m[0].bare = 120;
			}
			if (i % 700 == 300) {
				G.pane = 1 + end * 2 + i / 700, G.phase = PH_REPAIR, G.left = REPAIR, G.crew = 0;
				G.dot.x = FX(22), G.dot.y = end ? FX(24) : FX(80), fresh();
			}
			if (i % 700 == 500 && G.phase == PH_FACEOFF)
				G.out = 1 + (i > 700), G.left = SECS(3);
			in.dx = (i >> 5) % 3 - 1, in.dy = (i >> 6) % 3 - 1;
			n = G.pane * 8 + G.period;
			engine_step(&in), engine_step(&in);
			if (n != G.pane * 8 + G.period)
				fresh();
			draw_game(i & 1);
			seen |= 1 << G.phase;
			draw_page(!(i & 1)), draw_game(!(i & 1));
			if (memcmp(plat_page(0), plat_page(1), PAGE) && !bad++)
				printf("first at end %d, step %d, phase %d\n", end, i, G.phase);
			/* (and back to where it can be drawn a bit at a time) */
		}
	}
	CHECK(seen >> PH_REPAIR & 1, "a repair");
	CHECK(!bad, "%d pictures were not what a clean drawing is", bad);
	CHECK(inside(), "drew off the page");
}

/* the tries, where the clock was */
static void marks(void)
{
	static const struct { u8 taken; u32 marks; int box[5]; } is[] = {	/* (2 a goal, 1 none, 0 to come) */
		{ 0, 0, { 0, 0, 0, 0, 0 } }, { 3, 5, { 2, 1, 2, 0, 0 } }, { 5, 0x11, { 1, 1, 1, 2, 0 } }, { 9, 0x106, { 1, 2, 2, 1, 0 } },
	};
	int i, k;

	group = "tries";
	engine_start(PRO, 0, 5);
	draw_rink();
	fresh();
	for (i = 0; i < 4; i++) {
		G.so_taken[YOU] = is[i].taken, G.so_marks[YOU] = is[i].marks;
		draw_game(0);
		for (k = 0; k < 5; k++) {
			int lit = 121 - ink(0, 42 + k * 14, 161, 53 + k * 14, 172), what = lit == 121 ? 2 : lit == 40 ? 0 : 1;

			CHECK(what == is[i].box[k], "%d tries, box %d: %d lit", is[i].taken, k, lit);
		}
	}
}

static void numbers(void)
{
	int n, base, was[13];

	group = "numbers";
	start(PRO);
	G.goals[YOU] = 0;
	draw_game(0);
	base = 94 * 30 - ink(0, 18, 62, 112, 92);
	CHECK(base > 0 && base % 9 == 0, "whole lamps: %d", base);
	for (n = 0; n <= 12; n++) {
		G.goals[YOU] = G.goals[CPU] = n;
		draw_game(0);
		was[n] = 94 * 30 - ink(0, 18, 62, 112, 92);
		CHECK(was[n] == 94 * 30 - ink(0, 18, 116, 112, 146), "%d: yours and the CPU's are alike", n);
		if (n > 9)
			CHECK(was[n] == was[1] + was[n - 10], "%d is a 1 and a %d", n, n - 10);
	}
	/* the clock: 1:00 at the start, 0:59 a step later */
	G.clock = PERIOD;
	draw_game(0);
	n = ink(0, 18, 160, 112, 190);
	G.clock = PERIOD - 1;
	draw_game(0);
	CHECK(n == ink(0, 18, 160, 112, 190), "it rounds up");
	G.clock = PERIOD - 60;
	draw_game(0);
	CHECK(n != ink(0, 18, 160, 112, 190), "0:59");
}

int main(void)
{
	group = "memory";
	art_cut = 1;
	CHECK(!draw_open(), "half the pictures aren't enough");
	art_cut = 0, art_mark = 0;
	CHECK(!draw_open(), "nor is some other file");
	art_mark = 5;
	CHECK(!draw_open(), "nor another version's");
	art_mark = -1;
	no_memory = 1;
	CHECK(!draw_open(), "says when there isn't the memory");
	no_memory = 0;
	guard_pages();
	CHECK(draw_open(), "opens");
	{
		unsigned long all = 0;
		int i;

		for (i = 0; i < nblocks; i++) {
			all += blocks[i].n;
			CHECK(blocks[i].n <= 32768, "a block of %lu", blocks[i].n);
		}
#ifdef SMALL
		CHECK(all <= 56 * 1024, "the Lisa's 56 KB: %lu", all);
#else
		CHECK(all <= 96 * 1024, "the Macs' 96 KB: %lu", all);
#endif
	}
	menu_screen();
	rink_shape();
	no_trails(0);
	everywhere();
	places();
	shifts();
	numbers();
	bench();
	broken();
	marks();
	side = 0;
	no_trails(0);
	side = 2;
	broken();
	no_trails(1);
	no_trails(0);
	everywhere();
	marker();
	bench();
	return checked("drawing");
}
