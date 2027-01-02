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

/* (each_frame: what is held at this look) */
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

/* a clean start for a test */
static void begin(void)
{
	lines = looks = opens = closes = beeps = flips = closed = 0;
	ticks = 1000;
	frame_ticks = 2;
	each_frame = play_script;
}

/* press and let go, one after the other; then Space, or Q */
static int press(const unsigned *k, int n, unsigned last)
{
	int i;

	begin();
	for (i = 0; i < n; i++)
		hold(2 + 4 * i, k[i]), hold(4 + 4 * i, 0);
	hold(2 + 4 * n, last);
	return menu();
}

#define PRESS(...)	press((const unsigned[]){ __VA_ARGS__ }, sizeof (const unsigned[]){ __VA_ARGS__ } / sizeof(unsigned), K_SHOOT)

/* the arrows, and what each pick starts */
static void the_menu(void)
{
	int i;

	group = "menu";
	pick.row = ROW_LEVEL, pick.level = ROOKIE;
	CHECK(PRESS(K_RIGHT, K_RIGHT, K_RIGHT) == 1 && pick.level == LEGEND, "three to the right is Legend, and no farther: %d", pick.level);
	begin();
	hold(2, K_LEFT), hold(14, 0), hold(16, K_OK);
	CHECK(menu() == 1 && pick.level == PRO, "a key held is one step: %d", pick.level);
	pick.row = ROW_GAME, pick.side = 2;
	CHECK(PRESS(K_LEFT) == 1 && pick.side == 1 && pick.level == PRO, "left is 1 on 1: %d", pick.side);
	CHECK(PRESS(K_LEFT) == 1 && pick.side == 1, "and no farther: %d", pick.side);
	CHECK(PRESS(K_RIGHT, K_RIGHT) == 1 && pick.side == 0, "the other end's the shootout: %d", pick.side);
	pick.row = ROW_YOU;
	CHECK(PRESS(K_UP) == 1 && pick.row == ROW_YOU, "the top row");
	CHECK(PRESS(K_DOWN, K_DOWN, K_DOWN, K_DOWN) == 1 && pick.row == ROW_LEVEL, "the bottom one: %d", pick.row);
	pick.row = ROW_YOU, pick.team[0] = 1, pick.team[1] = 2;
	CHECK(PRESS(K_RIGHT) == 1 && pick.team[0] == 3, "past the CPU's team: %d", pick.team[0]);
	CHECK(PRESS(K_LEFT) == 1 && pick.team[0] == 1, "and back: %d", pick.team[0]);
	CHECK(PRESS(K_LEFT, K_LEFT) == 1 && pick.team[0] == 13, "round from the first to the last: %d", pick.team[0]);
	CHECK(PRESS(K_DOWN, K_RIGHT) == 1 && pick.team[1] == 3, "the CPU's: %d", pick.team[1]);
	for (i = 0; i < 40; i++) {
		pick.row = i & 1;
		change(i % 3 ? 1 : -1);
		CHECK(pick.team[0] != pick.team[1] && pick.team[0] < TEAMS && pick.team[1] < TEAMS, "never the same team");
	}
	begin();
	hold(0, K_SHOOT), hold(10, 0), hold(12, K_QUIT);
	CHECK(menu() == 0 && looks > 10, "a key held since before doesn't count");
	have_box = 0;
	CHECK(PRESS(K_BOX) == 1, "B does nothing without a game");
	have_box = 1;
	CHECK(press(0, 0, K_BOX) == 3, "and shows the last one's box score");
	have_box = 0;
	begin();
	closed = 1;
	memset(plat_page(0), 0x55, 8);
	CHECK(menu() == 0, "closed from the desktop");
	CHECK(plat_page(0)[0] == 0x55, "and then nothing's drawn: there may be no window");
	pick.row = ROW_YOU, pick.side = 2, pick.level = ROOKIE, pick.team[0] = 1, pick.team[1] = 2;
}

/* the record, and what was picked, from one time to the next */
static void kept(void)
{
	static const struct picks start = { ROW_YOU, 2, ROOKIE, { 1, 2 }, 0 };
	static const struct { int so, period, winner, row, col; } how[] = {
		{ 0, 3, YOU, LEGEND, 0 }, { 0, 3, CPU, LEGEND, 1 }, { 0, OVERTIME, YOU, LEGEND, 0 }, { 0, OVERTIME, CPU, LEGEND, 2 },
		{ 2, SHOOTOUT, CPU, LEGEND, 2 }, { 1, SHOOTOUT, YOU, 3, 0 }, { 1, SHOOTOUT, CPU, 3, 1 },
	};
	static unsigned short was[4][3];
	int i;

	group = "record";
	engine_start(LEGEND, 1, 1);
	for (i = 0; i < 7; i++) {
		memcpy(was, record, sizeof was);
		G.so = how[i].so, G.period = how[i].period, G.winner = how[i].winner;
		count_game();
		was[how[i].row][how[i].col]++;
		CHECK(!memcmp(was, record, sizeof was), "game %d is counted in its place", i);
	}
	record[1][1] = 300;
	memcpy(was, record, sizeof was);
	pick = (struct picks){ ROW_YOU, 0, LEGEND, { 13, 4 }, 1 };
	keep();
	memset(record, 0, sizeof record), pick = start;
	recall();
	CHECK(!memcmp(was, record, sizeof was), "the record comes back");
	CHECK(pick.side == 0 && pick.level == LEGEND && pick.team[0] == 13 && pick.team[1] == 4 && pick.quiet == 1, "and what was picked");
	for (i = 0; i < nsaved; i++) {
		memset(record, 0, sizeof record), pick = start;
		saved[i] ^= 0x40;
		recall();
		saved[i] ^= 0x40;
		CHECK(!memcmp(&pick, &start, sizeof pick) && !record[1][1], "byte %d spoiled: none of it's used", i);
	}
	nsaved = 5;
	recall();
	CHECK(!memcmp(&pick, &start, sizeof pick), "nor half of it");
	nsaved = 0, memset(record, 0, sizeof record);
}

#ifndef LISA
/* M turns the sound off and on again, and it stays off in a game */
static void quiet(void)
{
	group = "sound";
	begin();
	pick.quiet = 0;
	hold(4, K_MENU), hold(6, 0), hold(10, K_QUIT);
	CHECK(menu() == 0 && pick.quiet == 1, "M in the menu: off");
	engine_start(PRO, 1, 1);
	beeps = tunes = 0;
	G.events = EV_SHOT, sounds();
	G.events = EV_GOAL_YOU, sounds();
	CHECK(!beeps && !tunes, "nothing's heard");
	begin();
	hold(4, K_MENU), hold(6, 0), hold(10, K_QUIT);
	CHECK(menu() == 0 && !pick.quiet, "and on");
	beeps = tunes = 0;
	G.events = EV_SHOT, sounds();
	G.events = EV_GOAL_CPU, sounds();
	CHECK(beeps == 1 && tunes == 1, "a beep for a shot and a tune for a goal: %d, %d", beeps, tunes);
	begin();
	hold(4, K_MENU), hold(6, 0), hold(40, K_QUIT);
	play(1, ROOKIE);
	CHECK(pick.quiet == 1, "M in a game too");
	pick.quiet = 0;
}
#endif

/* number 67: your teammate on that team, and no one else */
static void the_67(void)
{
	group = "number 67";
	pick.team[0] = TEAM_67, pick.team[1] = 1;
	begin(), hold(4, K_QUIT), play(2, PRO);
	CHECK(G.wears_67 == 1, "your teammate on that team");
	begin(), hold(4, K_QUIT), play(1, PRO);
	CHECK(G.wears_67 == -1, "not alone");
	pick.team[0] = TEAM_67 + 1;
	begin(), hold(4, K_QUIT), play(2, PRO);
	CHECK(G.wears_67 == -1, "nor on another team");
	pick.team[0] = 1, pick.team[1] = 2;
}

/* the whole program, from opening to closing */
static void whole(void)
{
	group = "start to end";
	begin();
	hold(2, K_SHOOT), hold(4, 0), hold(20, K_QUIT), hold(22, 0), hold(30, K_QUIT);
	CHECK(game_main(0, 0) == 0, "a clean end");
	CHECK(opens == 1 && closes == 1, "the screen is given back: %d, %d", opens, closes);
	begin();
	no_memory = 1;
	CHECK(game_main(0, 0) && closes == 1 && sorries == 1, "without memory too, and it says so");
	no_memory = 0;
	draw_open();
}

static i16 clock_was;
static u32 now_was;
static int phase_was;

/* (each_frame: how far the game got while paused) */
static void pause_watch(void)
{
	play_script();
	if (looks == 400)
		now_was = G.now;
	if (looks == 600)
		clock_was = (i16)(G.now - now_was);
}

/* P stops everything, and starts it again */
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
/* (each_frame: T, and then a key at the results) */
static void finish_test(void)
{
	play_script();
	/* (the results are up when neither game runs: Space, a while after) */
	keys = looks < 5 ? 0 : looks < 8 ? K_TEST : 0;
	if (!test_end && looks > 1000)
		keys = looks & 64 ? K_QUIT : 0;
}

/* it measures what it should, and plays the same game each time */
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

/* the game goes as fast whatever the picture rate */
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

/* (each_frame: you, alone on the ice, and how far you went) */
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

/* up is toward their net on the screen, whichever end that is */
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

/* (each_frame: you with the puck, or without, and what was called) */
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

/* X passes and C calls, in either order */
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
static unsigned at_end;
/* (each_frame: still tapping as the game ends, and then a key) */
static void tap_at_end(void)
{
	static int since;

	keys = 0;
	if (G.phase != PH_OVER)
		since = 0;
	else if (++since < 20)
		keys = since & 2 ? K_SHOOT : 0;		/* (still tapping away) */
	else if (since == 60)
		keys = at_end;
	if (++looks > 200000)
		closed = 1;
}

/* whole games with no one at the keys: an end, a record, sounds */
static void a_game(void)
{
	int side;

	group = "a whole game";
	for (side = 0; side <= 2; side++) {
		begin();
		saves = 0;
		CHECK(play(side, LEGEND) == 0 && closed, "waits at the end till it's closed");
		CHECK(G.phase == PH_OVER && G.winner >= 0 && G.n == (G.so ? 1 : 2 * side), "the game is over: phase %d", G.phase);
		CHECK(saves == 1 && have_box, "it's on the record, once: %d", saves);
#ifdef LISA
		CHECK(!beeps && !tunes, "no sounds");
		CHECK(!playing, "the keys are for typing again");
#else
		CHECK(beeps > 5, "%d sounds", beeps);
#endif
		CHECK(inside(), "drew off the page");
	}
	for (side = 0; side < 3; side++) {
		begin();
		each_frame = tap_at_end;
		at_end = side == 0 ? K_SHOOT : side == 1 ? K_MENU : K_QUIT;
		CHECK(play(0, ROOKIE) == (side == 0) && !closed, "Space plays again, M and Q go to the menu: %d", side);
	}
	begin();
	hold(300, K_QUIT);
	CHECK(play(1, PRO) == 0 && !have_box, "no box score for a game that's left");
}

#ifdef LISA
/* ---- the Lisa's window: something over it, and then gone ---- */

static u32 stood;
static int played[2];
/* (each_frame: it's covered at 100, looked at at 200, and P goes on at 300) */
static void cover_watch(void)
{
	play_script();
	if (looks == 100) {
		lost = 1, stood = 0;
		memset(plat_page(0) + 30 * STRIDE, 0x55, SW / 8);
	}
	if (looks == 110)
		stood = G.now, played[0] = playing;
	if (looks == 200)
		stood = G.now - stood, played[1] = playing;
}

static void over_it(void)
{
	static unsigned char was[PAGE];

	group = "something over the window";
	begin();
	hold(50, K_QUIT);
	menu();
	memcpy(was, plat_page(0), PAGE);
	memset(plat_page(0) + 40 * STRIDE, 0x55, SW / 8), lost = 1;
	begin();
	hold(50, K_QUIT);
	menu();
	CHECK(!memcmp(was, plat_page(0), PAGE) && !lost && inside(), "the menu's drawn again");

	begin();
	each_frame = cover_watch;
	hold(300, K_PAUSE), hold(305, 0), hold(400, K_QUIT);
	plays = 0;
	play(1, ROOKIE);
	CHECK(!stood && !played[0] && !played[1], "a game stands still, its keys for typing: %lu", (unsigned long)stood);
	CHECK(G.now > 150 && plays >= 4 && !playing, "P goes on with it");
	CHECK(inside(), "drew outside the window");
}
#endif

int main(void)
{
	guard_pages();
	draw_open();
	the_menu();
	kept();
#ifdef LISA
	over_it();
#else
	quiet();
#endif
	the_67();
	whole();
	pausing();
	speed();
	the_speed_test();
	other_way_up();
	passing();
	a_game();
	return checked("menu and game loop");
}
