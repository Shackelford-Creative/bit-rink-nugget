/* SPDX-License-Identifier: GPL-2.0-only */
/* draw.h: the pictures, in black and white. No machine in it: it draws on pages. */
#ifndef DRAW_H
#define DRAW_H
#include "plat.h"

#define TEAMS	14

int draw_open(void);			/* the pictures and its memory; 0 without them */
/* the glass, as it is now: call it when G.pane changes, or the ends do, then draw both pages */
void draw_pane(void);
void draw_sides(int switched);		/* which ends: gets the players ready */
void draw_rink(void);			/* the whole rink screen, kept to one side */
void draw_page(int page);		/* that, onto a page */
void draw_game(int page);		/* what moved, and any message */
void draw_menu(int side, int level);	/* the title and the choices, on both pages */
void draw_choices(int side, int level);	/* (just the choices: skaters a side or 0 for a shootout, and the level) */
void draw_speed(int two, int one);	/* the speed test's results: tenths of a picture a second */

#endif
