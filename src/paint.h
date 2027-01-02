/* SPDX-License-Identifier: GPL-2.0-only */
/* paint.h: what draw.c and screens.c share: plain drawing, for what's drawn once */
#ifndef PAINT_H
#define PAINT_H
#include "fixed.h"
#include "draw.h"

/* where a whole screen is drawn: on the Mac kept to one side, for draw_page to put on a page, and on the
 * Lisa, which hasn't the memory, the window itself */
#ifdef LISA
#define sheet	plat_page(0)
/* the first byte of row y of what's being drawn on, which has wide bytes a row: the screen's, or the
 * rink's own (draw.c) */
extern i16 wide;
static inline u8 *row(u8 *p, int y) { return p + MUL((i16)y, wide); }
#else
extern u8 *bg;
#define sheet	bg
#define wide	STRIDE
static inline u8 *row(u8 *p, int y) { return p + ((u16)y << 6); }
#endif
/* x0..x1-1, y0..y1-1; v: 0 white, 1 black, 2 a dot pattern */
void rect(u8 *p, int x0, int y0, int x1, int y1, int v);
void frame(u8 *p, int x0, int y0, int x1, int y1, int in, int edge);	/* a rect with a line around it */
/* words, in Bit Rink's 5 x 7 letters (the Lisa: 5 x 5), size times as big */
void text(u8 *p, int x, int y, const char *s, int size, int v);
void centered(u8 *p, int cx, int y, const char *s, int size, int v);	/* their middle at cx */
void number(char *s, int n);		/* 0 to 99, as text */
void crowd(u8 *p, i16 x0, i16 y0, i16 x1, i16 y1);	/* the stands, or that part of them (by whole bytes) */
/* a team's crest, 16 x 16 times size, or with mark its 7 x 7 one (size 1). (The Lisa: two thirds the rows) */
void crest(u8 *p, int x, int y, int team, int size, int mark);

/* The same, by the Mac's rows, which is how the screens are laid out: on the Lisa each goes DOWN to two
 * thirds as far, and a line one row thick stays one */
#define DOWN(n)	((n) * RINK_Y / 3)
#ifdef LISA
static inline void RECT(u8 *p, int x0, int y0, int x1, int y1, int v)
{
	const int a = DOWN(y0), b = DOWN(y1);

	rect(p, x0, a, x1, b > a || y1 <= y0 ? b : a + 1, v);
}
#define FRAME(p, x0, y0, x1, y1, in, edge)	frame(p, x0, DOWN(y0), x1, DOWN(y1), in, edge)
#define TEXT(p, x, y, s, size, v)		text(p, x, DOWN(y), s, size, v)
#define CENTERED(p, cx, y, s, size, v)		centered(p, cx, DOWN(y), s, size, v)
#define CREST(p, x, y, team, size, mark)	crest(p, x, DOWN(y), team, size, mark)
#else
#define RECT		rect
#define FRAME		frame
#define TEXT		text
#define CENTERED	centered
#define CREST		crest
#endif

/* the teams, in game.h; and what the games and levels are called */
extern const struct team { const char *name, *code; } teams[];
extern const char *const game_name[], *const level_name[];

#endif
