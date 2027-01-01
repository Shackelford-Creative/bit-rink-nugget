/* SPDX-License-Identifier: GPL-2.0-only */
/* test_main.c: the menu and the game's loop, with keys held by a script */
#include "check.h"
#include "fakeplat.h"

#define main game_main
#include "../src/main.c"
#undef main

static int looks;		/* how often the keys have been read */
static struct { int at; unsigned keys; } script[40];
static int lines;

/* from the nth look on, these keys; the last line quits if the test doesn't */
static void hold(int at, unsigned k) { script[lines].at = at, script[lines++].keys = k; }

static void play_script(void)
{
	int i;

	keys = 0;
	for (i = 0; i < lines; i++)
		if (looks >= script[i].at)
			keys = script[i].keys;
	if (++looks > 200000)
		closed = 1;
}

static void begin(void)
{
	lines = looks = opens = closes = beeps = flips = closed = 0;
	ticks = 1000;
	frame_ticks = 2;
	each_frame = play_script;
}

static void the_menu(void)
{
	int level, side = 2;

	group = "menu";
	begin();
	level = ROOKIE;
	hold(2, K_RIGHT), hold(20, 0), hold(22, K_RIGHT), hold(24, 0), hold(26, K_RIGHT), hold(28, 0), hold(30, K_SHOOT);
	CHECK(menu(&side, &level) == 1 && level == LEGEND, "three to the right is Legend, and no farther: %d", level);
	begin();
	hold(2, K_LEFT), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&side, &level) == 1 && level == PRO, "a key held is one step: %d", level);
	begin();
	hold(2, K_UP), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&side, &level) == 1 && side == 1 && level == PRO, "up is 1 on 1: %d", side);
	begin();
	hold(2, K_DOWN), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&side, &level) == 1 && side == 2 && level == PRO, "down is 2 on 2 again: %d", side);
	begin();
	hold(2, K_DOWN), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&side, &level) == 1 && side == 0, "and once more, the shootout: %d", side);
	begin();
	hold(2, K_UP), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&side, &level) == 1 && side == 2, "up from there is 2 on 2: %d", side);
	begin();
	hold(0, K_SHOOT), hold(10, 0), hold(12, K_QUIT);
	CHECK(menu(&side, &level) == 0 && looks > 10, "a key held since before doesn't count");
	begin();
	closed = 1;
	CHECK(menu(&side, &level) == 0, "closed from the desktop");
}

static void whole(void)
{
	group = "start to end";
	begin();
	hold(2, K_SHOOT), hold(4, 0), hold(20, K_QUIT), hold(22, 0), hold(30, K_QUIT);
	CHECK(game_main(0, 0) == 0, "a clean end");
	CHECK(opens == 1 && closes == 1, "the screen is given back: %d, %d", opens, closes);
	begin();
	no_memory = 1;
	CHECK(game_main(0, 0) == 0 && closes == 1, "without memory too");
	no_memory = 0;
	draw_open();
}

static i16 clock_was;
static u32 now_was;
static int phase_was;

static void pause_watch(void)
{
	play_script();
	if (looks == 400)
		now_was = G.now;
	if (looks == 600)
		clock_was = (i16)(G.now - now_was);
}

static void pausing(void)
{
	group = "pause";
	begin();
	each_frame = pause_watch;
	hold(390, K_PAUSE), hold(395, 0), hold(605, K_PAUSE), hold(610, 0), hold(700, K_QUIT);
	CHECK(play(1, ROOKIE) == 0, "quits");
	CHECK(clock_was == 0, "nothing moves: %d steps", clock_was);
	CHECK(G.now > now_was + 100, "and it goes on after");
}

static int blanks_a_frame;
static void finish_test(void)
{
	play_script();
	/* (the results are up when neither game runs: Space, a while after) */
	keys = looks < 5 ? 0 : looks < 8 ? K_TEST : 0;
	if (!test_end && looks > 1000)
		keys = looks & 64 ? K_QUIT : 0;
}

static void the_speed_test(void)
{
	int a, b;
	u32 first;

	group = "speed test";
	for (blanks_a_frame = 1; blanks_a_frame <= 4; blanks_a_frame++) {
		begin();
		frame_ticks = blanks_a_frame;
		a = speed_of(2), b = 6015 / (10 * blanks_a_frame);
		CHECK(a >= b - 2 && a <= b + 2, "%d blanks a picture: %d tenths, not %d", blanks_a_frame, a, b);
		CHECK(!test_end, "and it's over");
	}
	begin();
	speed_of(2), first = G.seed;
	ticks += 12345;
	speed_of(2);
	CHECK(G.seed == first, "the same game every time");
	begin();
	hold(100, K_QUIT);
	CHECK(speed_of(2) == -1, "Q stops it");
	begin();
	each_frame = finish_test;
	CHECK(game_main(0, 0) == 0 && flips > 1700, "T in the menu, to the results and out: %d", flips);
	draw_speed(223, 441);
	CHECK(inside(), "the results fit");
}

static void speed(void)
{
	static const int each[] = { 1, 2, 3, 6, 60 };
	int i;

	group = "speed";
	for (i = 0; i < 5; i++) {
		unsigned long t;

		begin();
		frame_ticks = each[i];
		hold(300, K_QUIT);
		t = ticks;
		play(1, PRO);
		t = ticks - t;
		if (each[i] <= 6)
			CHECK(G.now + 2 * each[i] >= t && G.now <= t, "%d blanks a frame: %lu steps in %lu", each[i], (unsigned long)G.now, t);
		else
			CHECK(G.now <= 300 * 6, "a long stop isn't made up for: %lu", (unsigned long)G.now);
	}
}

/* in the even periods the rink is the other way up, and so are the keys */
static double went;
static pos from;

static void push_watch(void)
{
	play_script();
	if (looks == 1) {
		G.phase = PH_LIVE;
		G.period = phase_was;
		G.clock = PERIOD - 1;
		G.sk[0].p.x = POS(20), G.sk[0].p.y = POS(52);
		G.sk[1].p.x = POS(70), G.sk[1].p.y = POS(20);
		G.pk.x = POS(70), G.pk.y = POS(80);
		from = G.sk[0].p;
	}
	if (looks == 10)
		went = (G.sk[0].p.y - from.y) / 16777216.;
}

static void other_way_up(void)
{
	group = "ends";
	for (phase_was = 1; phase_was <= 2; phase_was++) {
		begin();
		each_frame = push_watch;
		hold(1, K_UP), hold(20, K_QUIT);
		play(1, PRO);
		CHECK(phase_was == 1 ? went < -1 : went > 1, "up, in period %d: %f", phase_was, went);
	}
}

/* in 2-on-2: X passes and, without the puck, calls for it, as C does */
static int passes, calls, give;

static void pass_watch(void)
{
	play_script();
	if (looks == 1)
		G.phase = PH_LIVE, G.clock = PERIOD - 1, G.pass_to = -1;
	if (looks == 1 || looks == 3) {
		G.pk.x = POS(42), G.pk.y = give ? G.sk[0].p.y - POS(6) : POS(20);
		if (give)
			G.pk.x = G.sk[0].p.x;
		G.pv.x = G.pv.y = 0;
		G.sk[2].p.y = G.sk[3].p.y = POS(20);
	}
	passes += G.pass_to == 1 && G.pass_feed;
	calls += G.call > 0;
}

static void passing(void)
{
	static const unsigned press[2] = { K_PASS, K_CALL };
	int k;

	group = "passing";
	for (k = 0; k < 4; k++) {
		begin();
		each_frame = pass_watch;
		give = k < 2, passes = calls = 0;
		hold(3, press[k & 1]), hold(6, 0), hold(8, K_QUIT);
		play(2, PRO);
		CHECK((passes > 0) == (k == 0), "%d: passed %d", k, passes);
		CHECK((calls > 0) == (k != 0), "%d: called %d", k, calls);
	}
}

/* nobody at the keys: it must still get to the end, and wait there */
static void a_game(void)
{
	int side;

	group = "a whole game";
	for (side = 0; side <= 2; side++) {
		begin();
		CHECK(play(side, LEGEND) == 0 && closed, "waits at the end till it's closed");
		CHECK(G.phase == PH_OVER && G.winner >= 0 && G.n == (G.so ? 1 : 2 * side), "the game is over: phase %d", G.phase);
		CHECK(beeps > 5, "%d sounds", beeps);
		CHECK(inside(), "drew off the page");
	}
}

int main(void)
{
	guard_pages();
	draw_open();
	the_menu();
	whole();
	pausing();
	speed();
	the_speed_test();
	other_way_up();
	passing();
	a_game();
	return checked("menu and game loop");
}
