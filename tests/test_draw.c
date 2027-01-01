/* SPDX-License-Identifier: GPL-2.0-only */
/* test_draw.c: the drawing's tests, on a made-up machine */
#include "check.h"
#include "fakeplat.h"
#include "../src/paint.h"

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

/* a new game at that level, drawn */
static void start(int level)
{
	engine_start(level, side, 5);
	draw_rink();
	fresh();
}

/* what is picked shows, and a change of pick draws the same menu as starting over */
static void menu_screen(void)
{
	static unsigned char want[PAGE];
	static const int y0[] = { 102, 150, 200, 232 }, left[] = { 290, 112, 201 }, right[] = { 400, 196, 285 };
	int i, k, row, t;

	group = "menu";
	for (row = 0; row < ROWS_N; row++)
		for (k = 0; k < 3; k++) {
			pick.row = row, pick.side = pick.level = k;
			draw_menu(0);
			CHECK(!memcmp(plat_page(0), plat_page(1), PAGE), "both pages the same");
			/* (what's picked is white, just inside its frame) */
			for (i = 0; i < 3; i++) {
				int b = ink(0, 114 + i * 98, 234, 200 + i * 98, 237), w = right[i] - left[i] - 4;

				CHECK(i == k ? b == 0 : b == 86 * 3, "level %d, box %d: %d", k, i, b);
				b = ink(0, left[i] + 2, 202, right[i] - 2, 205);
				CHECK(i == k ? b == 0 : b == w * 3, "%d a side, box %d: %d", k, i, b);
			}
			for (i = 0; i < 2; i++)
				CHECK((ink(0, 200, y0[i] + 2, 390, y0[i] + 5) == 0) == (i == row), "row %d, team %d", row, i);
			for (i = 0; i < 4; i++)
				CHECK((ink(0, 102, y0[i], 110, y0[i] + 26) < 8 * 26) == (i == row), "row %d is pointed at, not %d", row, i);
		}
	/* every team fits, and changing a row is the same as drawing it all */
	for (t = 0; t < TEAMS; t++) {
		pick.row = ROW_YOU, pick.team[0] = t, pick.team[1] = (t + 5) % TEAMS;
		draw_menu(1);
		CHECK(ink(0, 376, 102, 383, 146) == 0 && ink(0, 376, 152, 383, 192) == 7 * 40, "%s stays clear of the arrow", teams[t].name);
		memcpy(want, plat_page(0), PAGE);
		pick.row = ROW_LEVEL, pick.side = 1, pick.level = LEGEND, pick.team[0] = 3, pick.team[1] = 4;
		draw_menu(1);
		pick.side = pick.level = 2;
		draw_choices(ROW_GAME), draw_choices(ROW_LEVEL);
		pick.row = ROW_YOU, pick.team[0] = t, pick.team[1] = (t + 5) % TEAMS;
		for (i = 0; i < ROWS_N; i++)
			draw_choices(i);
		CHECK(!memcmp(want, plat_page(0), PAGE) && !memcmp(want, plat_page(1), PAGE), "a row at a time is the same");
	}
	pick.team[0] = 1, pick.team[1] = 2, pick.side = 2;
	CHECK(inside(), "drew off the page");
}

/* src/game.h: what a fork changes has to fit */
static void names(void)
{
	int i, j;

	group = "src/game.h";
	CHECK(strlen(GAME) && strlen(GAME) <= 27 && !strchr(GAME, ':'), "GAME: a file's name on the floppy");
	CHECK(strlen(GAME_TITLE) <= 16 && strlen(GAME_LINE) <= 50 && strlen(GAME_HOME) <= 50, "the title and the two lines");
	CHECK(!strpbrk(GAME_TITLE GAME_LINE GAME_HOME, "abcdefghijklmnopqrstuvwxyz"), "capitals only: there are no small letters");
	for (i = 0; i < TEAMS; i++) {
		CHECK(teams[i].name && strlen(teams[i].name) <= 15 && strlen(teams[i].code) == 3, "team %d", i + 1);
		for (j = 0; j < i; j++)
			CHECK(strcmp(teams[i].code, teams[j].code), "%s twice", teams[i].code);
	}
}

/* each crest is what art/crests.txt says, at each size, wherever it starts */
static void crest_shapes(void)
{
	static char rows[TEAMS][23][20];
	char line[80];
	FILE *f = fopen("art/crests.txt", "r");
	int t = -1, r = 0, x, y, at, size, bad = 0;

	group = "crests";
	if (strcmp(ART_FILE, "art/bit-rink.art"))
		return;		/* (other pictures, which have no such drawing) */
	while (f && fgets(line, sizeof line, f)) {
		if (!strncmp(line, "team ", 5)) {
			line[strcspn(line, "\n")] = 0;
			t++, r = 0;
			CHECK(t < TEAMS && !strcmp(line + 5, teams[t].name), "the same teams in the same order: %s", line + 5);
		} else if (t >= 0 && t < TEAMS && strchr(".#_%:", line[0]) && r < 23)
			memcpy(rows[t][r++], line, 16);
	}
	if (f)
		fclose(f);
	CHECK(t == TEAMS - 1, "%d teams", t + 1);
	for (t = 0; t < TEAMS; t++)
		for (at = 0; at < 8; at++)
			for (size = 1; size <= 2; size++) {
				u8 *p = plat_page(0);
				const int mark = size == 1 && at & 1, n = mark ? 7 : 16;

				memset(p, 0xff, PAGE);
				crest(p, 40 + at, 30, t, size, mark);
				for (y = -3; y < n * size + 3; y++)
					for (x = -3; x < n * size + 3; x++) {
						const int out = x < 0 || y < 0 || x >= n * size || y >= n * size;
						const int off = x < -2 || y < -2 || x >= n * size + 2 || y >= n * size + 2;
						const char c = out ? '_' : rows[t][(mark ? 16 : 0) + y / size][x / size];
						const int want = off || c == '#' || (c == '%' && (x ^ y) & 1) || (c == ':' && !(x & 1) && !(y & 1));

						bad += black(0, 40 + at + x, 30 + y) != want;
					}
			}
	CHECK(!bad, "%d pixels aren't the crest's", bad);
}

static int lit(int x0, int y0, int x1, int y1) { return (x1 - x0) * (y1 - y0) - ink(0, x0, y0, x1, y1); }

/* the box score for each kind of game */
static void boxes(void)
{
	int k;

	group = "box score";
	for (k = 0; k <= 2; k++) {
		int y, lines = 0;

		engine_start(PRO, k, 5);
		draw_rink();
		fresh();
		draw_game(0), draw_game(1);
		G.phase = PH_OVER, G.winner = YOU, G.period = k ? 3 : SHOOTOUT;
		G.goals[0] = 12, G.goals[1] = 10, G.shots[0] = 112, G.shots[1] = 250, G.saves[0] = 240, G.saves[1] = 100;
		G.draws = 27, G.draws_won = 27;
		G.by[0] = 12, G.by[NSKATERS] = 3, G.by[NSKATERS - 1] = 1, G.helped[1] = 9;
		record[1][0] = 9999, record[1][1] = 9999, record[1][2] = 9999;
		record[3][0] = record[3][1] = 1;
		draw_box(1);
		CHECK(!memcmp(plat_page(0), plat_page(1), PAGE), "both pages the same");
		for (y = 206; y < 278; y += 12)
			lines += lit(390, y, 402, y + 7) > 0;
		CHECK(lines == (k ? 2 * k + 2 : 0), "%d a side: %d skaters", k, lines);
		CHECK(lit(66, 32, 71, 312) == 0 && lit(441, 32, 446, 312) == 0, "nothing touches the frame");
		CHECK((lit(72, 140, 440, 180) > 0) == (k > 0), "no tables for a shootout");
		CHECK(!ink(0, 20, 300, 21, 301) == !ink(1, 20, 300, 21, 301), "the game's behind it");
		G.by[NSKATERS] = G.by[NSKATERS - 1] = 0;
		G.so = k ? 2 : 1, G.so_goals[0] = 3, G.so_goals[1] = 2, G.winner = CPU;
		draw_box(0);
		for (lines = 0, y = 206; y < 278; y += 12)
			lines += lit(390, y, 402, y + 7) > 0;
		CHECK(lines == 2 * k, "no line for an extra skater with no points: %d", lines);
		CHECK(inside(), "drew off the page");
	}
	memset(record, 0, sizeof record);
}

/* the lines are where they belong, and both halves match */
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

/* you and the CPU are at the right end, the right way up, in each period */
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

/* 6 and 7 take turns going up and down, each picture the same as one drawn from nothing */
static void six_seven(void)
{
	static unsigned char clean[PAGE];
	int left, moved = 0, was = -1;

	group = "6-7";
	start(PRO);
	G.goals[YOU] = 6, G.goals[CPU] = 7;
	G.phase = PH_GOAL, G.six_seven = 1;
	for (left = 276; left > 0; left -= 20) {
		int six;

		G.left = left;
		fresh();
		draw_game(0);
		memcpy(clean, plat_page(0), PAGE);
		G.left = left + 43;
		fresh();
		draw_game(0);
		G.left = left;
		draw_game(0);
		CHECK(!memcmp(plat_page(0), clean, PAGE), "%d left", left);
		six = lit(256 - 42, 74 + 8, 256 - 22, 74 + 16);
		moved += was >= 0 && six != was;
		was = six;
	}
	CHECK(moved >= 4, "it moved %d times", moved);
	G.six_seven = 0;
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

/* the scoreboard's numerals: 0 to 12 for both, and the clock */
static void numbers(void)
{
	int n, base, was[13];

	group = "numbers";
	start(PRO);
	G.goals[YOU] = 0;
	draw_game(0);
	base = 64 * 30 - ink(0, 48, 62, 112, 92);
	CHECK(base > 0 && base % 9 == 0, "whole lamps: %d", base);
	for (n = 0; n <= 12; n++) {
		G.goals[YOU] = G.goals[CPU] = n;
		draw_game(0);
		was[n] = 64 * 30 - ink(0, 48, 62, 112, 92);
		CHECK(was[n] == 64 * 30 - ink(0, 48, 116, 112, 146), "%d: yours and the CPU's are alike", n);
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
	names();
	crest_shapes();
	boxes();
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
	six_seven();
	bench();
	return checked("drawing");
}
