/* draw.h: the pictures, in black and white. No machine in it: it draws on pages. */
#ifndef DRAW_H
#define DRAW_H
#include "plat.h"

int draw_open(void);			/* its memory; 0 if there isn't enough */
void draw_sides(int switched);		/* which ends: gets the players ready */
void draw_rink(void);			/* the whole rink screen, kept to one side */
void draw_page(int page);		/* that, onto a page */
void draw_game(int page);		/* what moved, and any message */
void draw_menu(int level);		/* the title and the level, on both pages */
void draw_levels(int level);	/* (just the three levels, on both pages) */

#endif
