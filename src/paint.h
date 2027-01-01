/* SPDX-License-Identifier: GPL-2.0-only */
/* paint.h: what draw.c and screens.c share: plain drawing, for what's drawn once */
#ifndef PAINT_H
#define PAINT_H
#include "fixed.h"
#include "draw.h"

extern u8 *bg;		/* the screen without anything that moves; draw_page puts it on a page */

/* the first byte of row y of a page */
static inline u8 *row(u8 *p, int y) { return p + ((u16)y << 6); }
/* x0..x1-1, y0..y1-1; v: 0 white, 1 black, 2 a dot pattern */
void rect(u8 *p, int x0, int y0, int x1, int y1, int v);
void frame(u8 *p, int x0, int y0, int x1, int y1, int in, int edge);	/* a rect with a line around it */
/* words, in Bit Rink's 5 x 7 letters, size times as big */
void text(u8 *p, int x, int y, const char *s, int size, int v);
void centered(u8 *p, int cx, int y, const char *s, int size, int v);	/* their middle at cx */
void number(char *s, int n);		/* 0 to 99, as text */
void crowd(u8 *p);			/* a whole screen of the stands */
/* a team's crest, 16 x 16 times size, or with mark its 7 x 7 one (size 1) */
void crest(u8 *p, int x, int y, int team, int size, int mark);

/* the teams, in game.h; and what the games and levels are called */
extern const struct team { const char *name, *code; } teams[];
extern const char *const game_name[], *const level_name[];

#endif
