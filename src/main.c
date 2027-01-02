/* SPDX-License-Identifier: GPL-2.0-only */
/* main.c: the game from the menu to the final horn and round again. It joins
 * the rules (engine.h), the pictures (draw.h) and the machine (plat.h), which
 * don't know of each other: it reads the keys, steps the rules as often as the
 * clock says, and has each picture drawn on the page that isn't showing. */
#include "engine.h"
#include "draw.h"
#include "game.h"

#ifndef LISA
/* goals have a tune each: nothing much moves meanwhile. (plat.h says how they're written) */
static const char you_score[] = "T200 V6 G4/16 C5 E5 G5/8 E5/16 G5/4";
static const char cpu_scores[] = "T180 V6 E4/8 C4 A3/4";
/* (... and six, seven, six, seven, with the numbers on the screen) */
static const char six_seven[] = "T83 V6 G4/32 C5 E5 G5/16 R/4 E4/4 G4 E4 G4";
#endif

/* the sounds: one voice, and short, because sound costs the processor. (The Lisa has none) */
#ifdef LISA
#define sounds()	((void)0)
#else
static void sounds(void)
{
	u32 e = G.events;

	if (pick.quiet)
		return;
	if (e & (EV_GOAL_YOU | EV_GOAL_CPU))
		plat_tune(G.six_seven ? six_seven : e & EV_GOAL_YOU ? you_score : cpu_scores);
	else if (e & (EV_HORN | EV_FINAL))
		plat_beep(165, 100);
	else if (e & EV_GLASS)
		plat_beep(3000, 120);
	else if (e & EV_SNAP)
		plat_beep(1800, 25);
	else if (e & (EV_PULLED | EV_STICK))
		plat_beep(990, 60);
	else if (e & EV_WHISTLE)
		plat_beep(2000, 60);
	else if (e & EV_SAVE)
		plat_beep(330, 40);
	else if (e & EV_POST)
		plat_beep(1400, 30);
	else if (e & EV_SHOT)
		plat_beep(520, 20);
	else if (e & EV_PASS)
		plat_beep(600, 15);
	else if (e & EV_CHECK)
		plat_beep(110, 30);
	else if (e & EV_DROP)
		plat_beep(700, 20);
}
#endif

/* ---- the speed test ---- */
/* T in the menu: half a minute of each game, the same one every time, with
 * made-up keys, and then how many pictures a second it showed */
#define TEST_TICKS	1800			/* half a minute of ticks */
static unsigned long test_end;		/* when it ends, or 0: not testing */
static unsigned test_pictures;		/* how many it has shown */
static u32 test_dice;			/* what the made-up keys come from */

/* a new made-up key or two every third of a second, by the game's own clock */
static unsigned test_keys(void)
{
	static const u16 ways[8] = { K_UP, K_UP | K_LEFT, K_UP | K_RIGHT, K_LEFT, K_RIGHT, K_DOWN, K_UP, 0 };
	static unsigned k;
	static u32 next;

	if (!G.now)
		next = 0, k = 0;
	if (G.now >= next) {
		u32 d = rnd(&test_dice);

		next = G.now + 20;
		k = ways[d & 7] | (d & 0x18 ? 0 : K_PASS) | (d & 0x60 ? 0 : K_CALL) | (d & 0x80 ? K_SHOOT : 0);
	}
	/* (tapping, at a face-off) */
	return G.phase == PH_DRAW ? G.now & 8 ? K_SHOOT : 0 : k;
}

/* ---- what's kept: the record, and what was picked last ---- */

/* 34 bytes: "BRK" and the layout's version; the game, level and two teams; 1 if
 * the sound is off; the record, 12 numbers of two bytes, high byte first; and the sum of all those.
 * A new layout needs a new version number, and to read the old (RELEASING.md) */
#define KEPT	34
static void keep(void)
{
	unsigned char b[KEPT] = { 'B', 'R', 'K', '1', pick.side, pick.level, pick.team[0], pick.team[1], pick.quiet };
	int i;

	for (i = 0; i < 12; i++)
		b[9 + 2 * i] = record[i / 3][i % 3] >> 8, b[10 + 2 * i] = record[i / 3][i % 3];
	for (i = 0; i < KEPT - 1; i++)
		b[KEPT - 1] += b[i];
	plat_save(b, KEPT);
}

/* (anything that isn't right leaves it all as it starts) */
static void recall(void)
{
	unsigned char b[KEPT], sum = 0;
	int i;

	if (plat_load(b, KEPT) != KEPT)
		return;
	for (i = 0; i < KEPT - 1; i++)
		sum += b[i];
	if (sum != b[KEPT - 1] || b[0] != 'B' || b[1] != 'R' || b[2] != 'K' || b[3] != '1' ||
	    b[4] > 2 || b[5] > LEGEND || b[6] >= TEAMS || b[7] >= TEAMS || b[6] == b[7] || b[8] > 1)
		return;
	pick.side = b[4], pick.level = b[5], pick.team[0] = b[6], pick.team[1] = b[7], pick.quiet = b[8];
	for (i = 0; i < 12; i++)
		record[i / 3][i % 3] = b[9 + 2 * i] << 8 | b[10 + 2 * i];
}

/* the game that's just over, on the record (a shootout after a tie is an
 * overtime loss, as Bit Rink has it) */
static void count_game(void)
{
	unsigned short *r = &record[G.so == 1 ? 3 : G.level][G.winner == YOU ? 0 : G.so != 1 && G.period >= OVERTIME ? 2 : 1];

	if (*r < 9999)
		++*r;
}

/* ---- the menu ---- */

/* the arrows, left or right: the row's next choice */
static void change(int by)
{
	static const u8 order[3] = { 2, 0, 1 };		/* (1 on 1, 2 on 2, shootout) */
	static const u8 at[3] = { 1, 2, 0 };
	int n;

	switch (pick.row) {
	case ROW_YOU:
	case ROW_CPU:
		n = pick.team[pick.row];
		do
			n = n + by < 0 ? TEAMS - 1 : n + by == TEAMS ? 0 : n + by;
		while (n == pick.team[!pick.row]);
		pick.team[pick.row] = n;
		break;
	case ROW_GAME:
		n = order[pick.side] + by;
		pick.side = at[CLAMP(n, 0, 2)];
		break;
	case ROW_LEVEL:
		n = pick.level + by;
		pick.level = CLAMP(n, ROOKIE, LEGEND);
	}
	draw_choices(pick.row);
}

static int have_box;		/* G is a game that got to its end */

/* 0 to quit, 1 to play, 2 for the speed test, 3 for the box score */
static int menu(void)
{
	unsigned was = ~0u, k, go;

	if (plat_closed())
		return 0;
	draw_menu(have_box);
	for (;;) {
		k = plat_keys();
		go = k & ~was;
		if (plat_lost())
			draw_menu(have_box);
		if ((go & K_QUIT) || plat_closed())
			return 0;
		if (go & (K_SHOOT | K_OK))
			return 1;
		if (go & K_TEST)
			return 2;
		if (go & K_BOX && have_box)
			return 3;
#ifndef LISA
		if (go & K_MENU) {
			pick.quiet ^= 1;
			draw_sound();
		}
#endif
		if (go & (K_LEFT | K_RIGHT))
			change(go & K_LEFT ? -1 : 1);
		if (go & (K_UP | K_DOWN)) {
			const int from = pick.row, to = from + (go & K_UP ? -1 : 1);

			if (to >= 0 && to < ROWS_N) {
				pick.row = to;
				draw_choices(from);
				draw_choices(to);
			}
		}
		was = k;
		plat_wait();
		plat_flip();
	}
}

/* waits for one of these keys, pressed from now on (not by someone still
 * tapping away at the game): which, or 0 if the desktop wants us gone. again draws the screen once more,
 * if something was over it */
static unsigned wait_key(unsigned want, unsigned long ignore, void (*again)(void))
{
	unsigned long start = plat_ticks();
	unsigned was = ~0u, k;

	for (;;) {
		plat_wait();
		plat_flip();
		if (plat_closed())
			return 0;
		k = plat_keys();
		if (plat_lost())
			again();
		if (k & ~was & want && plat_ticks() - start >= ignore)
			return k & ~was & want;
		was = k;
	}
}

/* the rink, with the ends as they are this period */
static void new_ends(void)
{
	int pg;

	draw_sides(!(G.period & 1));
	draw_pane();
	for (pg = 0; pg < PAGES; pg++)
		draw_page(pg);
}

/* what wait_key waits under: the box score of an old game, or of the one that's just over */
static void old_box(void) { draw_box(0); }
static void new_box(void)
{
	draw_rink();
	new_ends();
	draw_box(1);
}

/* the keys, as the rules take them */
static void to_input(unsigned k, struct input *in)
{
	in->dx = !!(k & K_RIGHT) - !!(k & K_LEFT);
	in->dy = !!(k & K_DOWN) - !!(k & K_UP);
	in->shoot = !!(k & K_SHOOT);
	in->pass = !!(k & K_PASS);
	in->call = !!(k & K_CALL);
	in->pull = !!(k & K_PULL);
	if (!(G.period & 1))
		in->dx = -in->dx, in->dy = -in->dy;
}

/* a game: 0 to leave it, 1 for another. 2: the speed test's over */
static int play(int side, int level)
{
	unsigned k = 0, was = ~0u;
	unsigned long last;
	int period, pane = 0, paused = 0;

	have_box = 0;
	engine_start(level, side, test_end ? 1 : plat_ticks() * 2654435761u + 1);
	if (side == 2 && pick.team[YOU] == TEAM_67)
		G.wears_67 = 1;		/* (your teammate) */
	draw_rink();
	new_ends();
	period = G.period;
	plat_play(1);
	last = plat_ticks();
	if (test_end)
		test_end = last + TEST_TICKS, test_pictures = 0, test_dice = 1;
	for (;;) {
		unsigned long now = plat_ticks();
		struct input in;
		int n = now - last;

		last = now;
		k = plat_keys();
		if ((k & ~was & K_QUIT) || plat_closed()) {
			plat_play(0);
			return 0;
		}
		if (plat_lost()) {
			paused = 1;
			plat_play(0);
			draw_rink();
			new_ends();
		}
		if (test_end) {
			if (now >= test_end) {
				test_end = now - test_end + TEST_TICKS;	/* (how long it took) */
				plat_play(0);
				return 2;
			}
			test_pictures++;
			k = 0;
		}
		if (k & ~was & K_PAUSE) {
			paused = !paused;
			plat_play(!paused);
		}
#ifndef LISA
		if (k & ~was & K_MENU)
			pick.quiet ^= 1;
#endif
		if (G.phase == PH_BREAK && G.period < 3 && k & ~was & (K_SHOOT | K_OK))
			G.left = 1;
		was = k;
		to_input(k, &in);
		/* the rules go by the clock, whatever the drawing manages (but a long
		 * stop, such as a disk's, isn't made up for) */
		if (n > 6)
			n = 6;
		while (!paused && n-- > 0) {
			/* (new ones each step, so it's the same game however fast it draws) */
			if (test_end)
				to_input(test_keys(), &in);
			engine_step(&in);
			sounds();
		}
		if (G.phase == PH_OVER) {
			plat_play(0);
			/* (the last of it on the page that shows, for behind the box score) */
			plat_wait();
			draw_game(plat_back());
			plat_flip();
			have_box = 1;
			count_game();
			draw_box(1);
			keep();
			return !!(wait_key(K_SHOOT | K_OK | K_MENU | K_QUIT, 45, new_box) & (K_SHOOT | K_OK));
		}
		if (G.period != period || G.pane != pane) {
			period = G.period, pane = G.pane;
			new_ends();
		}
		plat_wait();
		draw_game(plat_back());
		plat_flip();
	}
}

/* tenths of a picture a second (HZ100), or -1 if it was stopped */
static int speed_of(int side)
{
	int ran;

	test_end = 1;
	ran = play(side, PRO);
	side = ran == 2 ? (int)(test_pictures * (unsigned long)HZ100 / (test_end * 10)) : -1;
	test_end = 0;
	return side;
}

static int two, one;
static void speeds(void) { draw_speed(two, one); }

/* both games, and the results till a key is pressed */
static void speed_test(void)
{
	two = speed_of(2), one = two < 0 ? -1 : speed_of(1);
	if (one < 0)
		return;
	speeds();
	wait_key(K_SHOOT | K_OK | K_QUIT, 0, speeds);
}

/* argv[0] is the program's own file, which the pictures are in */
int main(int argc, char **argv)
{
	int go, ok;

	if (!plat_open(argc > 0 ? argv[0] : 0))
		return 1;
	if ((ok = draw_open())) {
		recall();
		while ((go = menu())) {
			if (go == 2)
				speed_test();
			else if (go == 3) {
				old_box();
				wait_key(K_SHOOT | K_OK | K_MENU | K_QUIT | K_BOX, 0, old_box);
			} else
				while (play(pick.side, pick.level))
					;
		}
	}
	plat_close();
	if (!ok)
		plat_sorry("There isn't enough memory free.");
	return !ok;
}
