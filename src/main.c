/* SPDX-License-Identifier: GPL-2.0-only */
/* main.c: Bit Rink, from the menu to the final horn and round again */
#include "engine.h"
#include "draw.h"

/* the sounds: one voice, and short, because sound costs the processor */
static void sounds(void)
{
	u32 e = G.events;

	if (e & (EV_GOAL_YOU | EV_GOAL_CPU))
		plat_beep(e & EV_GOAL_YOU ? 880 : 220, 90);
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

/* ---- the speed test ---- */
/* T in the menu: half a minute of each game, the same one every time, with
 * made-up keys, and then how many pictures a second it showed */
#define TEST_TICKS	1800
static unsigned long test_end;		/* 0: not testing */
static unsigned test_pictures;
static u32 test_dice;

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

/* the menu: 0 to quit, 2 for the speed test */
static int menu(int *side, int *level)
{
	unsigned was = ~0u, k;

	draw_menu(*side, *level);
	for (;;) {
		k = plat_keys();
		if ((k & ~was & K_QUIT) || plat_closed())
			return 0;
		if (k & ~was & (K_SHOOT | K_OK))
			return 1;
		if (k & ~was & K_TEST)
			return 2;
		if (k & ~was & (K_LEFT | K_RIGHT)) {
			*level += k & K_LEFT ? -1 : 1;
			*level = CLAMP(*level, ROOKIE, LEGEND);
			draw_choices(*side, *level);
		}
		if (k & ~was & (K_UP | K_DOWN)) {
			/* (down goes 1 on 1, 2 on 2, shootout) */
			*side = (*side + (k & K_UP ? 2 : 1)) % 3;
			draw_choices(*side, *level);
		}
		was = k;
		plat_wait();
		plat_flip();
	}
}

/* the rink, with the ends as they are this period */
static void new_ends(void)
{
	int pg;

	draw_sides(!(G.period & 1));
	draw_pane();
	for (pg = 0; pg < 2; pg++)
		draw_page(pg);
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

/* a game: 0 to leave it. 2: the speed test's over */
static int play(int side, int level)
{
	unsigned k = 0, was = ~0u;
	unsigned long last;
	int period, pane = 0, paused = 0;

	engine_start(level, side, test_end ? 1 : plat_ticks() * 2654435761u + 1);
	draw_rink();
	new_ends();
	period = G.period;
	last = plat_ticks();
	if (test_end)
		test_end = last + TEST_TICKS, test_pictures = 0, test_dice = 1;
	for (;;) {
		unsigned long now = plat_ticks();
		struct input in;
		int n = now - last;

		last = now;
		k = plat_keys();
		if ((k & ~was & K_QUIT) || plat_closed())
			return 0;
		if (test_end) {
			if (now >= test_end) {
				test_end = now - test_end + TEST_TICKS;	/* (how long it took) */
				return 2;
			}
			test_pictures++;
			k = 0;
		}
		if (k & ~was & K_PAUSE)
			paused = !paused;
		if (G.phase == PH_OVER && k & ~was & (K_SHOOT | K_OK))
			return 1;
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
		if (G.period != period || G.pane != pane) {
			period = G.period, pane = G.pane;
			new_ends();
		}
		plat_wait();
		draw_game(plat_back());
		plat_flip();
	}
}

/* tenths of a picture a second (60.15 blanks), or -1 if it was stopped */
static int speed_of(int side)
{
	int ran;

	test_end = 1;
	ran = play(side, PRO);
	side = ran == 2 ? (int)(test_pictures * 6015UL / (test_end * 10)) : -1;
	test_end = 0;
	return side;
}

static void speed_test(void)
{
	unsigned k, go, was = ~0u;
	int two = speed_of(2), one = two < 0 ? -1 : speed_of(1);

	if (one < 0)
		return;
	draw_speed(two, one);
	do {
		plat_wait();
		plat_flip();
		k = plat_keys();
		go = k & ~was;
		was = k;
	} while (!(go & (K_SHOOT | K_OK | K_QUIT)) && !plat_closed());
}

int main(int argc, char **argv)
{
	int go, side = 2, level = ROOKIE;	/* (Bit Rink starts on 2 on 2 as well) */

	if (!plat_open(argc > 0 ? argv[0] : 0))
		return 1;
	if (draw_open())
		while ((go = menu(&side, &level))) {
			if (go == 2)
				speed_test();
			else
				while (play(side, level))
					;
		}
	plat_close();
	return 0;
}
