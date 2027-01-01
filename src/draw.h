/* SPDX-License-Identifier: GPL-2.0-only */
/* draw.h: the pictures, in black and white. No machine in it: it draws on the
 * two pages plat.h gives it. draw.c draws the rink and play, and screens.c the
 * menu, the box score and the speed test. What's played comes from G (engine.h). */
#ifndef DRAW_H
#define DRAW_H
#include "plat.h"

#define TEAMS	14			/* (game.h has their names) */

int draw_open(void);			/* the pictures and its memory; 0 without them */
/* the glass, as it is now: call it when G.pane changes, or the ends do, then draw both pages */
void draw_pane(void);
void draw_sides(int switched);		/* which ends: gets the players ready */
void draw_rink(void);			/* the whole rink screen, kept to one side */
void draw_page(int page);		/* that, onto a page */
void draw_game(int page);		/* what moved, and any message */

/* what's picked on the menu (screens.c) */
enum { ROW_YOU, ROW_CPU, ROW_GAME, ROW_LEVEL, ROWS_N };
struct picks {
	unsigned char row;		/* the row the arrows change */
	unsigned char side, level;	/* skaters a side, or 0 for a shootout */
	unsigned char team[2];		/* yours and the CPU's: never the same */
	unsigned char quiet;		/* the sound is off */
};
extern struct picks pick;
/* your games: won, lost, and lost in overtime or its shootout; by level, then just shootouts */
extern unsigned short record[4][3];

void draw_menu(int box);		/* the title and the choices, on both pages (box: there's a game to look back at) */
void draw_choices(int row);		/* (just one row, and which row it is) */
void draw_sound(void);			/* (just whether the sound is on) */
void draw_box(int over);		/* the box score, over the rink or (0) the crowd */
void draw_speed(int two, int one);	/* the speed test's results: tenths of a picture a second */

#endif
