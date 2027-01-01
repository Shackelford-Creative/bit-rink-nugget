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
	int level;

	group = "menu";
	begin();
	level = ROOKIE;
	hold(2, K_RIGHT), hold(20, 0), hold(22, K_RIGHT), hold(24, 0), hold(26, K_RIGHT), hold(28, 0), hold(30, K_SHOOT);
	CHECK(menu(&level) == 1 && level == LEGEND, "three to the right is Legend, and no farther: %d", level);
	begin();
	hold(2, K_LEFT), hold(4, 0), hold(6, K_OK);
	CHECK(menu(&level) == 1 && level == PRO, "a key held is one step: %d", level);
	begin();
	hold(0, K_SHOOT), hold(10, 0), hold(12, K_QUIT);
	CHECK(menu(&level) == 0 && looks > 10, "a key held since before doesn't count");
	begin();
	closed = 1;
	CHECK(menu(&level) == 0, "closed from the desktop");
}

static void whole(void)
{
	group = "start to end";
	begin();
	hold(2, K_SHOOT), hold(4, 0), hold(20, K_QUIT), hold(22, 0), hold(30, K_QUIT);
	CHECK(game_main() == 0, "a clean end");
	CHECK(opens == 1 && closes == 1, "the screen is given back: %d, %d", opens, closes);
	begin();
	no_memory = 1;
	CHECK(game_main() == 0 && closes == 1, "without memory too");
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
	CHECK(play(ROOKIE) == 0, "quits");
	CHECK(clock_was == 0, "nothing moves: %d steps", clock_was);
	CHECK(G.now > now_was + 100, "and it goes on after");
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
		play(PRO);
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
		play(PRO);
		CHECK(phase_was == 1 ? went < -1 : went > 1, "up, in period %d: %f", phase_was, went);
	}
}

/* nobody at the keys: it must still get to the end, and wait there */
static void a_game(void)
{
	group = "a whole game";
	begin();
	CHECK(play(LEGEND) == 0 && closed, "waits at the end till it's closed");
	CHECK(G.phase == PH_OVER, "the game is over: phase %d", G.phase);
	CHECK(beeps > 5, "%d sounds", beeps);
	CHECK(inside(), "drew off the page");
}

int main(void)
{
	guard_pages();
	draw_open();
	the_menu();
	whole();
	pausing();
	speed();
	other_way_up();
	a_game();
	return checked("menu and game loop");
}
