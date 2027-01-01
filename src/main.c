/* main.c: Bit Rink, from the menu to the final horn and round again */
#include "engine.h"
#include "draw.h"

/* the sounds: one voice, and short, because sound costs the processor */
static void sounds(void)
{
	u16 e = G.events;

	if (e & (EV_GOAL_YOU | EV_GOAL_CPU))
		plat_beep(e & EV_GOAL_YOU ? 880 : 220, 90);
	else if (e & (EV_HORN | EV_FINAL))
		plat_beep(165, 100);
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

/* the menu: 0 to quit */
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
		if (k & ~was & (K_LEFT | K_RIGHT)) {
			*level += k & K_LEFT ? -1 : 1;
			*level = CLAMP(*level, ROOKIE, LEGEND);
			draw_choices(*side, *level);
		}
		if (k & ~was & (K_UP | K_DOWN)) {
			*side = 3 - *side;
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
	for (pg = 0; pg < 2; pg++)
		draw_page(pg);
}

/* a game: 0 to leave it */
static int play(int side, int level)
{
	unsigned k = 0, was = ~0u;
	unsigned long last;
	int period, paused = 0;

	engine_start(level, side, plat_ticks() * 2654435761u + 1);
	draw_rink();
	new_ends();
	period = G.period;
	last = plat_ticks();
	for (;;) {
		unsigned long now = plat_ticks();
		struct input in;
		int n = now - last;

		last = now;
		k = plat_keys();
		if ((k & ~was & K_QUIT) || plat_closed())
			return 0;
		if (k & ~was & K_PAUSE)
			paused = !paused;
		if (G.phase == PH_OVER && k & ~was & (K_SHOOT | K_OK))
			return 1;
		if (G.phase == PH_BREAK && G.period < 3 && k & ~was & (K_SHOOT | K_OK))
			G.left = 1;
		was = k;
		in.dx = !!(k & K_RIGHT) - !!(k & K_LEFT);
		in.dy = !!(k & K_DOWN) - !!(k & K_UP);
		in.shoot = !!(k & K_SHOOT);
		in.pass = !!(k & K_PASS);
		in.call = !!(k & K_CALL);
		if (!(G.period & 1))
			in.dx = -in.dx, in.dy = -in.dy;
		/* the rules go by the clock, whatever the drawing manages (but a long
		 * stop, such as a disk's, isn't made up for) */
		if (n > 6)
			n = 6;
		while (!paused && n-- > 0) {
			engine_step(&in);
			sounds();
		}
		if (G.period != period) {
			period = G.period;
			new_ends();
		}
		plat_wait();
		draw_game(plat_back());
		plat_flip();
	}
}

int main(void)
{
	int side = 2, level = ROOKIE;	/* (Bit Rink starts on 2 on 2 as well) */

	if (!plat_open())
		return 1;
	if (draw_open())
		while (menu(&side, &level))
			while (play(side, level))
				;
	plat_close();
	return 0;
}
