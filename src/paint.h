/* SPDX-License-Identifier: GPL-2.0-only */
/* paint.h: what draw.c and screens.c share: plain drawing, for what's drawn once */
#ifndef PAINT_H
#define PAINT_H
#include "fixed.h"
#include "draw.h"

extern u8 *bg;		/* the screen without anything that moves; draw_page puts it on a page */

static inline u8 *row(u8 *p, int y) { return p + ((u16)y << 6); }
/* x0..x1-1, y0..y1-1; v: 0 white, 1 black, 2 a dot pattern */
void rect(u8 *p, int x0, int y0, int x1, int y1, int v);
void frame(u8 *p, int x0, int y0, int x1, int y1, int in, int edge);
/* words, in Bit Rink's 5 x 7 letters, size times as big */
void text(u8 *p, int x, int y, const char *s, int size, int v);
void centered(u8 *p, int cx, int y, const char *s, int size, int v);
void number(char *s, int n);		/* 0 to 99 */
void crowd(u8 *p);
void crest(u8 *p, int x, int y, int team, int size, int mark);

extern const struct team { const char *name, *code; } teams[];
extern const char *const game_name[], *const level_name[];

#endif
