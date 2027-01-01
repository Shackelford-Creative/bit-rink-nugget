/* SPDX-License-Identifier: GPL-2.0-only */
/* balance.c: full games, 1-on-1 and 2-on-2, by the test player, a line a level, to set
 * beside the same table from Bit Rink's own engine (tests/README.md). */
#include <stdio.h>
#include <stdlib.h>
#include "autopilot.h"

/* the test player steers to a spot: play a step with that as your target */
extern vec *engine_test_target;

/* balance [GAMES]: how many at each level */
int main(int c, char **v)
{
	static const char *names[] = { "rookie", "pro   ", "legend" };
	int games = c > 1 ? atoi(v[1]) : 300, level, side, n;

	for (side = 1; side < 3; side++) for (level = 0; level < 3; level++) {
		/* wins, losses, ties; goals and shots for and against; faceoffs and those won; then
		 * steps with the puck on you, your teammate or them, and all steps of play; passes */
		double w = 0, l = 0, t = 0, gf = 0, ga = 0, sf = 0, sa = 0, d = 0, dw = 0, mine = 0, mate = 0, theirs = 0, live = 0, passes = 0;

		for (n = 0; n < games; n++) {
			struct auto_state a = { 7919u * (n + 1), 0, 0, 0, 0 };

			engine_start(level, side, 2654435761u * (n + 1));
			while (G.phase != PH_OVER && !G.so) {	/* (a tie is one after overtime) */
				double tx, ty;
				struct input in = autopilot(&a, &tx, &ty);
				vec tv = { tx * 256, ty * 256 };

				engine_test_target = &tv;
				engine_step(&in);
				if (G.phase == PH_LIVE)
					live++, mine += has_puck(0), mate += side > 1 && !has_puck(0) && has_puck(1),
						theirs += has_puck(side) || (side > 1 && has_puck(3));
				passes += !!(G.events & EV_PASS);
			}
			w += G.winner == YOU, l += G.winner == CPU, t += G.winner < 0;
			gf += G.goals[0], ga += G.goals[1], sf += G.shots[0], sa += G.shots[1];
			d += G.draws, dw += G.draws_won;
		}
		printf("%d-on-%d %s W %.1f%% L %.1f%% T %.1f%%  goals %.2f-%.2f  shots %.1f-%.1f  draws %.1f won %.0f%%  puck %.0f%%+%.0f%%-%.0f%%  passes %.1f\n",
		       side, side, names[level], 100 * w / games, 100 * l / games, 100 * t / games, gf / games, ga / games,
		       sf / games, sa / games, d / games, 100 * dw / d, 100 * mine / live, 100 * mate / live, 100 * theirs / live, passes / games);
	}
	return 0;
}
