/* SPDX-License-Identifier: GPL-2.0-only */
/* draw.c: see draw.h
 *
 * The rink, the boards and the panels are drawn once into bg. Each frame puts
 * bg back where the players were (on the page being drawn, two frames ago),
 * then draws them where they are (in one go, from bg, for one that's clear of
 * the others). Each player's picture is kept ready shifted
 * to all sixteen places in a word, so drawing one is only ANDs and ORs, 32
 * pixels at a time.
 *
 * The Lisa (plat.h says what's different there) has no room for a whole screen
 * to one side, and only one page. Its bg is the rink alone, and a working copy
 * of that stands in for the page: what changed is drawn in it in the same way,
 * and then copied to the screen in one go, so that nothing half drawn shows.
 * The rest is drawn on the screen itself. Its players are kept ready at four
 * places, every other pixel of a byte, and one at an odd byte goes 8 pixels at
 * a time.
 */
/* (Nugget's build makes everything small; this file quick instead, for 5 KB, is
 * worth 2 pictures in 100. Only the whole file: a function by itself got slower) */
#if defined(__m68k__) && !defined(LISA)
#pragma GCC optimize("O2")
#endif
#include "engine.h"
#include "draw.h"
#include "paint.h"
#include "font.h"

#define RX	130		/* the rink on the screen: 3 pixels to a rink unit */
#define RY	DOWN(15)
#define RW	252		/* (84 units by 104) */
#define RH	DOWN(312)
#define VY	RINK_Y		/* rows to a unit */
#define RROWS	SH		/* the rows of bg, and bytes a row */
#ifdef LISA
#define RSTRIDE	34		/* (the last 2 aren't shown: a picture at the right edge has clear pixels there) */
#define RCOL	16		/* the byte it starts at, in the window */
#define ROFF(y)	(((u16)(y) << 5) + ((u16)(y) << 1))
#define REDGE	384		/* past the last pixel that shows */
i16 wide = STRIDE;		/* (RSTRIDE, for as long as the rink's drawn on) */
#define ON_RINK()	(wide = RSTRIDE)
#define ON_SCREEN()	(wide = STRIDE)
#else
#define RSTRIDE	STRIDE
#define ROFF(y)	((u16)(y) << 6)
#define ON_RINK()	((void)0)
#define ON_SCREEN()	((void)0)
#endif

/* the pictures: not in the program, but read with it (plat_art; mkart.py has
 * the file's layout) */
#define NPICS	17
#define CREST_N	78		/* bytes of a team's crest and mark */
static struct pic {
	u8 nb, h;		/* bytes a row, rows */
	u8 ax, ay;		/* where its feet are */
	u16 at;			/* where it starts in pic_data */
} pics[NPICS];
static const u8 *pic_data;	/* each row: its mask, then its black */
static const u8 *crests;	/* each team's: see crest() */

/* 0 if they aren't there, or aren't this version's */
static int art_open(void)
{
	unsigned long n = 0;
	const u8 *a = plat_art(&n), *p;
	u16 size;
	int i;

	if (!a || n < 8 || a[0] != 'B' || a[1] != 'R' || a[2] != 'A' || a[3] != 'R' || a[4] != 'T' ||
	    a[5] != 1 || a[6] != NPICS || a[7] != TEAMS || n < 8 + 6 * NPICS + 2)
		return 0;
	for (p = a + 8, i = 0; i < NPICS; i++, p += 6) {
		pics[i].nb = p[0], pics[i].h = p[1], pics[i].ax = p[2], pics[i].ay = p[3];
		pics[i].at = p[4] << 8 | p[5];
	}
	size = p[0] << 8 | p[1];
	pic_data = p + 2;
	crests = pic_data + size;
	for (i = 0; i < NPICS; i++)
		if (pics[i].at + (u32)pics[i].h * pics[i].nb * 2 > size)
			return 0;
	return crests + TEAMS * CREST_N <= a + n;
}

u8 *bg;				/* the screen without anything that moves (paint.h) */
#ifdef LISA
static u8 key_shown;		/* the PULL GOALIE key is on the screen */
static u8 *work;		/* ... and with it: the page, as far as the rink goes. (Both point where byte 0
				 * of row 0 would be, so that places are the window's) */
#endif
static u8 *sign;		/* the message over the ice, ready to copy */
#define SIGN_H	(DOWN(62) + (RINK_Y < 3))

/* ---- plain drawing, for what's drawn once ---- */

/* one pixel, if it is on the screen */
static void dot(u8 *p, int x, int y, int v)
{
	u8 b = 0x80 >> (x & 7);

	if ((unsigned)x >= SW || (unsigned)y >= SH)
		return;
	p = row(p, y) + (x >> 3);
	*p = v ? *p | b : *p & ~b;
}

/* n bytes of one pattern, four at a time where it can */
static void fill(u8 *q, i16 n, u8 ink)
{
	u32 four;

	if (n >= 8) {
		four = (u32)((u16)ink << 8 | ink);
		four |= four << 16;
		if ((unsigned long)q & 1)
			*q++ = ink, n--;
		for (; n >= 4; n -= 4, q += 4)
			*(u32 *)q = four;
	}
	while (n-- > 0)
		*q++ = ink;
}

/* (paint.h says what these draw.) x0..x1-1, y0..y1-1; v: 0 white, 1 black, 2 a dot pattern */
void rect(u8 *p, int x0, int y0, int x1, int y1, int v)
{
	int y, b0 = x0 >> 3, b1 = (x1 - 1) >> 3;
	u8 lm = 0xff >> (x0 & 7), rm = 0xff << (7 - ((x1 - 1) & 7));

	if (b0 == b1)
		lm &= rm;
	for (y = y0; y < y1; y++) {
		u8 *q = row(p, y), ink = v == 2 ? (y & 1 ? 0x55 : 0xaa) : v ? 0xff : 0;

		q[b0] = (q[b0] & ~lm) | (ink & lm);
		if (b0 == b1)
			continue;
		fill(q + b0 + 1, b1 - b0 - 1, ink);
		q[b1] = (q[b1] & ~rm) | (ink & rm);
	}
}

/* a box of in with a line one pixel wide around it, of edge */
void frame(u8 *p, int x0, int y0, int x1, int y1, int in, int edge)
{
	rect(p, x0, y0, x1, y1, edge);
	rect(p, x0 + 1, y0 + 1, x1 - 1, y1 - 1, in);
}

/* words, in Bit Rink's 5 x 7 letters, size times as big */
void text(u8 *p, int x, int y, const char *s, int size, int v)
{
	for (; *s; s++, x += 6 * size) {
		const u8 *g = font + (*s < ' ' || *s > 'Z' ? 0 : *s - ' ') * FONT_ROWS;
		int r, c;

		if (size == 1) {
			u8 *q = row(p, y) + (x >> 3);

			for (r = 0; r < FONT_ROWS; r++, q += wide) {
				u16 m = (u16)(g[r] << 8) >> (x & 7);

				if (v)
					q[0] |= m >> 8, q[1] |= m;
				else
					q[0] &= ~(m >> 8), q[1] &= ~m;
			}
			continue;
		}
		for (r = 0; r < FONT_ROWS; r++)
			for (c = 0; c < 5; c++)
				if (g[r] & 0x80 >> c)
					rect(p, x + c * size, y + r * size, x + (c + 1) * size, y + (r + 1) * size, v);
	}
}

/* how wide text makes that, in pixels */
static int width(const char *s, int size)
{
	int n = 0;

	while (*s++)
		n += 6 * size;
	return n - size;
}

/* text, its middle at cx */
void centered(u8 *p, int cx, int y, const char *s, int size, int v)
{
	text(p, cx - (width(s, size) >> 1), y, s, size, v);
}

/* the scoreboard's numerals, of separate lamps, 3 pixels in every 4: 20 x 28 (the Lisa: 20 x 20).
 * (Whole rows at once, over whatever's there: the clock has one every second) */
static void lamp(u8 *p, int x, int y, char ch)
{
	const u8 *g = font + (ch - ' ') * FONT_ROWS;
	u8 *q = row(p, y) + (x >> 3);
	const u32 all = 0xFFFFF000 >> (x & 7);
	i16 r, c, k;

	for (r = FONT_ROWS; r; r--, g++) {
		u32 lit = 0;

		for (c = 0x08; c < 0x100; c <<= 1)	/* (its right-hand lamp first) */
			lit = lit >> 4 | (*g & c ? 0xE0000000 : 0);
		lit = all & ~(lit >> (x & 7));
		for (k = 4; k; k--, q += wide) {
			const u32 v = k > 1 ? lit : all;

			q[0] |= all >> 24, q[1] |= all >> 16, q[2] |= all >> 8, q[3] |= all;
			q[0] &= ~(all >> 24) | v >> 24, q[1] &= ~(all >> 16) | v >> 16;
			q[2] &= ~(all >> 8) | v >> 8, q[3] &= ~all | v;
		}
	}
}

/* a few numerals, their middle at cx */
static void lamps(u8 *p, int cx, int y, const char *s)
{
	int x = cx - (width(s, 4) >> 1);

	for (; *s; s++, x += 24)
		lamp(p, x, y, *s);
}

/* half rows, as half the pixels across that are as long */
#define HALVES(n)	((n) * 3 / RINK_Y)

/* a ring r0 to r1 half pixels around a corner between pixels (a disk, if r0 is
 * 0), kept between rows top and bottom: row by row out from the middle */
static void ring(int cx, int cy, i16 r0, i16 r1, int v, int top, int bottom)
{
	i32 in = MUL(r0, r0), out = MUL(r1, r1);
	i16 y, a = r0 >> 1, b = r1 >> 1;	/* each edge's pixels from the middle */
	int k;

	for (y = 0; HALVES(2 * y + 1) < r1; y++) {
		i16 dy = HALVES(2 * y + 1);
		i32 d = MUL(dy, dy);

		while (b > 0 && MUL((i16)(2 * b - 1), (i16)(2 * b - 1)) + d >= out)
			b--;
		while (a > 0 && MUL((i16)(2 * a - 1), (i16)(2 * a - 1)) + d >= in)
			a--;
		for (k = 0; k < 2; k++) {
			int at = k ? cy + y : cy - 1 - y;

			if (b <= a || at < top || at >= bottom)
				continue;
			rect(bg, cx - b, at, cx - a, at + 1, v);
			rect(bg, cx + a, at, cx + b, at + 1, v);
		}
	}
}

/* a team's crest, 16 x 16 times size, or its mark, 7 x 7: in black, white and
 * two patterns of dots (mkart.py), on a white plate 2 pixels wider all round */
void crest(u8 *p, int x, int y, int team, int size, int mark)
{
	const i16 n = mark ? 7 : 16, across = n * size, down = DOWN(across * 3 + 1) / 3;
	const u8 *c = crests + team * CREST_N + (mark ? 64 : 0);
	u8 *q = row(p, y) + (x >> 3);
	i16 k, i, j;

	rect(p, x - 2, y - DOWN(2), x + across + 2, y + down + DOWN(2), 0);
	/* (the Lisa's two rows for three: a row of the crest again, or the next but one) */
	for (k = 0; k < down; k++, q += wide) {
		const i16 r = RINK_Y < 3 ? (k * 3 + 1) / (2 * size) : k / size;
		const u8 *from = c + (r < n ? r : n - 1) * (mark ? 2 : 4);
		/* (what each tone is on this row, from an even pixel) */
		const u8 odd = k & 1, tone[4] = { 0, odd ? 0 : 2, odd ? 2 : 1, 3 };
		u32 line = 0;
		i16 at = 0;

		for (i = 0; i < n; i++) {
			const u8 t = tone[from[i >> 2] >> (6 - 2 * (i & 3)) & 3];

			for (j = 0; j < size; j++, at++)
				line = line << 1 | (t >> (~at & 1) & 1);
		}
		line <<= 32 - across;
		q[0] |= line >> (24 + (x & 7)), q[1] |= line >> (16 + (x & 7));
		q[2] |= line >> (8 + (x & 7)), q[3] |= line >> (x & 7);
		if (x & 7)
			q[4] |= line << (8 - (x & 7));
	}
}

/* ---- the rink ---- */

#ifdef LISA
/* The Lisa's, whose parts are drawn apart (the rink's, in bg): each seat by where it is */
void crowd(u8 *p, i16 x0, i16 y0, i16 x1, i16 y1)
{
	i16 x, y;

	rect(p, x0, y0, x1, y1, 1);
	for (y = y0 + (3 - y0 % 3) % 3; y < y1 - 1; y += 3)
		for (x = x0 + (3 - x0 % 3) % 3 + (y & 1); x < x1 - 1; x += 3) {
			u16 s = (u16)MUL(x, 40503) ^ (u16)MUL(y, 25173);

			s ^= s >> 7, s = (u16)MUL(s, 2053), s ^= s >> 9;
			if ((s & 63) < 10) {
				u8 *q = row(p, y) + (x >> 3);
				u16 m = ~((u16)0xC000 >> (x & 7));

				q[0] &= m >> 8, q[wide] &= m >> 8;
				if ((x & 7) == 7)
					q[1] &= m, q[wide + 1] &= m;
			}
		}
}
#else
/* the stands: black, with a white dot two pixels square for about one seat in six. Always the same
 * ones, as the dice start from the same number. (x0 and x1 are multiples of 8) */
void crowd(u8 *p, i16 x0, i16 y0, i16 x1, i16 y1)
{
	i16 x, y;
	u16 s = 1979;

	rect(p, x0, y0, x1, y1, 1);
	for (y = y0; y < y1 - 1; y += 3)
		for (x = x0 + (y & 1); x < x1 - 1; x += 3) {
			s ^= s << 7, s ^= s >> 9, s ^= s << 8;
			if ((s & 63) < 10) {
				u8 *q = row(p, y) + (x >> 3);
				u16 m = ~((u16)0xC000 >> (x & 7));

				q[0] &= m >> 8, q[wide] &= m >> 8;
				if ((x & 7) == 7)
					q[1] &= m, q[wide + 1] &= m;
			}
		}
}
#endif

/* the boards' shape, mx pixels and my of the Mac's rows in from the rink picture's edge: filled */
static void boards(int mx, int my, int r, int v)
{
	i16 in = r;
	int y, x0 = RX + mx, x1 = RX + RW - mx, y0 = RY + DOWN(my), y1 = RY + RH - DOWN(my);

	for (y = y0; y < y1; y++) {
		int k = y - y0 < y1 - 1 - y ? y - y0 : y1 - 1 - y;

		if (k < DOWN(r)) {
			i16 dy = HALVES(2 * (DOWN(r) - k) - 1);
			i32 want = MUL(2 * r, 2 * r) - MUL(dy, dy);

			/* (from where the row before had it) */
			while (in > 0 && MUL(2 * (r - in) + 1, 2 * (r - in) + 1) < want)
				in--;
			while (in < r && MUL(2 * (r - in) - 1, 2 * (r - in) - 1) >= want)
				in++;
		} else
			in = 0;
		rect(bg, x0 + in, y, x1 - in, y + 1, v);
	}
}

/* a net: mesh, two posts and the bar at the back */
static void net(int top)
{
	int x0 = RX + NET_L * 3, x1 = RX + NET_R * 3, x, y;
	int y0 = RY + (top ? LINE_TOP - NET_DEPTH : LINE_BOT) * VY, y1 = y0 + NET_DEPTH * VY;

	rect(bg, x0, y0, x1, y1, 0);
	for (y = y0; y < y1; y++)
		for (x = x0; x < x1; x++)
			if (!((x + y) & 3) || !((x - y) & 3))
				dot(bg, x, y, 1);
	rect(bg, x0, y0, x0 + 2, y1, 1);
	rect(bg, x1 - 2, y0, x1, y1, 1);
	y = top ? y0 : y1 - 2;
	rect(bg, x0, y, x1, y + 2, 1);
}

/* a key and what it does, in the panel on the right */
static void key(u8 *p, int y, const char *k, const char *does)
{
	FRAME(p, 398, y, 496, y + 26, 1, 0);
	RECT(p, 399, y + 1, 495, y + 12, 0);
	TEXT(p, 403, y + 3, k, 1, 1);
	TEXT(p, 403, y + 15, does, 1, 0);
}

/* ---- the glass ---- */

static int turned;			/* the ends are switched */

#define PANE_H	DOWN(12)
#define PANE_N	6		/* bytes: 30 pixels, from any bit of a word */
static u8 pane_was[PANE_H][PANE_N];	/* what a broken one's gap is drawn over */
static u8 *pane_at;			/* ... and where, or 0 */

/* the broken pane behind a net, if there is one: what was there goes back first, so it can be called
 * again at any time */
void draw_pane(void)
{
#ifdef LISA
	static const u8 edge[PANE_H] = { 0, 3, 1, 5, 2, 6, 1 };
#else
	static const u8 edge[PANE_H] = { 0, 0, 3, 1, 5, 2, 6, 3, 1, 4 };
#endif
	int top = G.pane < 3, right = !(G.pane & 1), x, y, i, k;

	if (pane_at)
		for (i = 0; i < PANE_H; i++)
			for (k = 0; k < PANE_N; k++)
				pane_at[i * RSTRIDE + k] = pane_was[i][k];
	pane_at = 0;
	ON_SCREEN();
	if (!G.pane)
		return;
	if (turned)
		top = !top, right = !right;
	x = RX + (right ? 133 : 89);		/* (29.5 or 44.5, by 3) */
	y = top ? RY + VY : RY + RH - VY - PANE_H;
	/* (from an even place: one compiler copies these bytes as words, which
	 * stops a 68000 from an odd one) */
	ON_RINK();
	pane_at = row(bg, y) + (x >> 4 << 1);
	for (i = 0; i < PANE_H; i++)
		for (k = 0; k < PANE_N; k++)
			pane_was[i][k] = pane_at[i * RSTRIDE + k];
	/* gone, but for what sticks out of the frame at each end, and a few bits */
	for (i = 0; i < PANE_H; i++) {
		rect(bg, x + edge[i], y + i, x + 30 - edge[PANE_H - 1 - i], y + i + 1, i >= VY - 1 && i <= PANE_H - VY);
		if (i % 3 == 2)
			rect(bg, x + 9 + (i * 5) % 13, y + i, x + 11 + (i * 5) % 13, y + i + 1, 0);
	}
	ON_SCREEN();
}

/* the whole screen of a game but what moves, into bg */
void draw_rink(void)
{
	static const i8 spot[4][2] = { { 22, 24 }, { 62, 24 }, { 22, 80 }, { 62, 80 } };
	const int ix0 = RX + R_LEFT * 3, ix1 = RX + R_RIGHT * 3, cx = RX + R_CX * 3, cy = RY + R_CY * VY;
	int i;

	pane_at = 0;
	ON_RINK();
#ifdef LISA
	crowd(bg, RCOL * 8, 0, (RCOL + RSTRIDE) * 8, RROWS);
#else
	crowd(bg, 0, 0, SW, SH);
#endif
	/* the boards: a white cap, a black line, and the kick plate's dots */
	boards(3, 5, 42, 0);
	boards(5, 7, 41, 1);
	boards(7, 9, 40, 0);
	boards(9, 11, 38, 2);
	boards(11, 14, 37, 1);
	boards(12, 15, 36, 0);
	/* the lines */
	rect(bg, ix0, RY + 38 * VY - VY, ix1, RY + 38 * VY + VY, 2);
	rect(bg, ix0, RY + 66 * VY - VY, ix1, RY + 66 * VY + VY, 2);
	rect(bg, ix0, cy - DOWN(2), ix1, cy + DOWN(2), 1);
	rect(bg, ix0 + 3, RY + LINE_TOP * VY - 1, ix1 - 3, RY + LINE_TOP * VY, 1);
	rect(bg, ix0 + 3, RY + LINE_BOT * VY, ix1 - 3, RY + LINE_BOT * VY + 1, 1);
	ring(cx, cy, 0, 58, 0, 0, RROWS);
	ring(cx, cy, 58, 62, 2, 0, RROWS);
	ring(cx, cy, 56, 58, 1, 0, RROWS);
	ring(cx, cy, 0, 7, 1, 0, RROWS);
	for (i = 0; i < 4; i++) {
		int x = RX + spot[i][0] * 3, y = RY + spot[i][1] * VY;

		ring(x, y, 40, 42, 1, 0, RROWS);
		ring(x, y, 0, 7, 1, 0, RROWS);
	}
	ring(cx, RY + LINE_TOP * VY, 34, 36, 1, RY + LINE_TOP * VY, RROWS);
	ring(cx, RY + LINE_BOT * VY, 34, 36, 1, 0, RY + LINE_BOT * VY);
	net(1);
	net(0);

	ON_SCREEN();

	/* the scoreboard, and the keys */
#ifdef LISA
	crowd(sheet, 0, 0, RCOL * 8, SH);	/* (either side of the rink, which draw_page shows) */
	crowd(sheet, REDGE, 0, SW, SH);
	key_shown = 0;
#endif
	FRAME(sheet, 6, 40, 124, 262, 1, 0);
	FRAME(sheet, 9, 43, 121, 259, 1, 0);
	for (i = 0; i < 2; i++) {
		CENTERED(sheet, 65, 50 + i * 54, teams[pick.team[i]].code, 1, 0);
		CREST(sheet, 27, 66 + i * 54, pick.team[i], 1, 0);
	}
	RECT(sheet, 14, 96, 116, 97, 0);
	RECT(sheet, 14, 150, 116, 151, 0);
	RECT(sheet, 14, 218, 116, 219, 0);
	CENTERED(sheet, 65, 228, game_name[G.side], 1, 0);
	CENTERED(sheet, 65, 242, level_name[G.level], 1, 0);
	i = G.side > 1 ? 262 : 228;
	FRAME(sheet, 388, 40, 506, i, 1, 0);
	FRAME(sheet, 391, 43, 503, i - 3, 1, 0);
	CENTERED(sheet, 447, 52, "KEYS", 1, 0);
	key(sheet, 68, "ARROWS", "SKATE");
	key(sheet, 98, "SPACE", G.side ? "SHOOT/POKE" : "SHOOT");
	if (G.side > 1) {
		key(sheet, 128, "X", "PASS");
		key(sheet, 158, "C", "PASS BACK");
		key(sheet, 188, "P", "PAUSE");
		key(sheet, 218, "Q", "QUIT");
		return;
	}
	key(sheet, 128, "P", "PAUSE");
	key(sheet, 158, "Q", "QUIT");
	CENTERED(sheet, 447, 198, G.side ? "HOLD SPACE FOR" : "STEER TO PICK", 1, 0);
	CENTERED(sheet, 447, 210, G.side ? "A SLAP SHOT" : "A CORNER", 1, 0);
}

/* ---- what moves ---- */

enum { NSPR = NSKATERS + 6 };	/* and two goalies, the puck, a broken stick, and a bubble and the arrow over heads */
/* the slots pictures are kept ready in: four for skaters (a side's two strides), then these */
enum { S_GOALIE = 4, S_PUCK = 6, S_ARROW, S_HEY, S_BITS, S_BARE, SLOTS };
static const u8 pics_for[2][6] = {	/* (in order: you x 2, the CPU x 2, your goalie, theirs) */
	{ 0, 1, 6, 7, 8, 11 }, { 2, 3, 4, 5, 9, 10 }
};
#ifdef LISA
#define PLACES	4		/* how many places each picture is kept ready at, */
#define APART_BY	2		/* ... and the pixels from one to the next */
#else
#define PLACES	16
#define APART_BY	1
#endif
static u8 *ready[SLOTS];		/* the pictures in use, each at all its places */
static u16 ready_size[SLOTS];		/* the bytes of one place */
static i16 ready_words[SLOTS];		/* ... and the words across it */
static const struct pic *who[SLOTS];	/* which picture it is */

/* words across a picture, wherever in its first one it starts */
static u16 pic_words(const struct pic *p) { return (p->nb * 8 + (PLACES - 1) * APART_BY + 15) >> 4; }
/* bytes for a picture at one place: a mask and a black word for each word across */
static u16 pic_size(const struct pic *p) { return (u16)p->h * pic_words(p) * 4; }

/* a picture at each of its places. Each row goes two words at a time (one at
 * the end, if there's one left): first what to keep of them, in 1s, then
 * their black */
static void get_ready(int slot, int n)
{
	const struct pic *p = &pics[n];
	const u8 *d = pic_data + p->at, *from = ready[slot];
	u8 *q = ready[slot];
	i16 words = pic_words(p), s, r, w, b;

	who[slot] = p;
	ready_size[slot] = pic_size(p);
	ready_words[slot] = words;
	for (r = p->h; r; r--, d += 2 * p->nb)
		for (w = 0; w < words; w += 2) {
			i16 bytes = words - w > 1 ? 4 : 2;

			for (b = 0; b < bytes; b++) {
				i16 at = 2 * w + b;

				q[b] = at < p->nb ? ~d[at] : 0xff;
				q[bytes + b] = at < p->nb ? d[p->nb + at] : 0;
			}
			q += 2 * bytes;
		}
	/* (then each is the one before, a little to the right) */
	for (s = 1; s < PLACES; s++)
		for (r = p->h; r; r--) {
			u8 keep = (u8)(0xff << (8 - APART_BY)), black = 0;

			for (w = 0; w < words; w += 2) {
				i16 bytes = words - w > 1 ? 4 : 2;

				for (b = bytes; b; b--) {
					u8 m = from[0], k = from[bytes];

					q[0] = m >> APART_BY | keep;
					q[bytes] = k >> APART_BY | black;
					keep = m << (8 - APART_BY);
					black = k << (8 - APART_BY);
					from++, q++;
				}
				from += bytes, q += bytes;
			}
		}
}

/* memory for them: a piece each, which is easier to find than one big one */
static int ready_open(void)
{
	int i, k;

	for (i = 0; i < SLOTS; i++) {
		u16 big = 0;

		for (k = 0; k < 2; k++) {
			u16 z = pic_size(&pics[i >= S_PUCK ? i + 6 : pics_for[k][i]]);

			if (z > big)
				big = z;
		}
		ready[i] = plat_mem((u32)big * PLACES);
		who[i] = 0;
		if (!ready[i])
			return 0;
	}
	return 1;
}

/* the pictures for these ends: you skate away from the camera in the odd periods, and toward it in the
 * even ones */
void draw_sides(int switched)
{
	int i;

	turned = switched;
	for (i = 0; i < SLOTS; i++) {
		const int n = i < S_PUCK ? pics_for[switched][i] : i + 6;

		if (who[i] != &pics[n])		/* (the puck's the same both ways) */
			get_ready(i, n);
	}
}

/* The rows, where most of a frame's time goes: for each width there is, h rows
 * from f to q through a picture at d, or from s to d as they are. The C is the
 * same thing, for other computers; the 68000's own compiler makes a third more
 * work of it.
 *
 * ROWS is the loop: a row's moves, then on to the next row, h times. STAMP and
 * COPY give it its registers. L_ and W_ put a picture's two words, or one, over
 * what's there (the mask keeps, the black adds); CL_ and CW_ only copy. */
#ifdef __m68k__
#define ROWS(h, one, a, b, ...) do { \
	i16 h_ = (h) - 1, skip_ = RSTRIDE - 2 * (one); \
	__asm__ volatile("1:\n\t" __VA_ARGS__ "adda.w %[skip],%[a_]\n\tadda.w %[skip],%[b_]\n\t" \
		"dbra %[h_],1b"
#define L_	"move.l (%[a_])+,%[v]\n\tand.l (%[p])+,%[v]\n\tor.l (%[p])+,%[v]\n\tmove.l %[v],(%[b_])+\n\t"
#define W_	"move.w (%[a_])+,%[v]\n\tand.w (%[p])+,%[v]\n\tor.w (%[p])+,%[v]\n\tmove.w %[v],(%[b_])+\n\t"
#define STAMP(h, n, f, q, d, rows) ROWS(h, n, f, q, rows) \
	: [h_] "+d" (h_), [a_] "+a" (f), [b_] "+a" (q), [p] "+a" (d), [v] "=&d" (v_) \
	: [skip] "d" (skip_) : "cc", "memory"); } while (0)
#define COPY(h, n, s, d, rows) ROWS(h, n, s, d, rows) \
	: [h_] "+d" (h_), [a_] "+a" (s), [b_] "+a" (d) : [skip] "d" (skip_) : "cc", "memory"); } while (0)
#define CL_	"move.l (%[a_])+,(%[b_])+\n\t"
#define CW_	"move.w (%[a_])+,(%[b_])+\n\t"
#define STAMP2(h, f, q, d)	do { u32 v_; STAMP(h, 2, f, q, d, L_); } while (0)
#define STAMP3(h, f, q, d)	do { u32 v_; STAMP(h, 3, f, q, d, L_ W_); } while (0)
#define STAMP4(h, f, q, d)	do { u32 v_; STAMP(h, 4, f, q, d, L_ L_); } while (0)
#ifdef LISA
/* (and from an odd byte, a byte at a time: B_'s black is that many past its mask) */
#define B_(n)	"move.b (%[a_])+,%[v]\n\tand.b (%[p])+,%[v]\n\tor.b " #n "(%[p]),%[v]\n\tmove.b %[v],(%[b_])+\n\t"
#define BL_	B_(3) B_(3) B_(3) B_(3) "addq.l #4,%[p]\n\t"
#define BW_	B_(1) B_(1) "addq.l #2,%[p]\n\t"
#define BYTES2(h, f, q, d)	do { u32 v_; STAMP(h, 2, f, q, d, BL_); } while (0)
#define BYTES3(h, f, q, d)	do { u32 v_; STAMP(h, 3, f, q, d, BL_ BW_); } while (0)
#define BYTES4(h, f, q, d)	do { u32 v_; STAMP(h, 4, f, q, d, BL_ BL_); } while (0)
/* (and to the screen, whose rows are longer) */
#define SHOW(h, n, s, d, rows) do { \
	i16 h_ = (h) - 1, skip_ = RSTRIDE - 2 * (n), skip2_ = STRIDE - 2 * (n); \
	__asm__ volatile("1:\n\t" rows "adda.w %[skip],%[a_]\n\tadda.w %[skip2],%[b_]\n\tdbra %[h_],1b" \
	: [h_] "+d" (h_), [a_] "+a" (s), [b_] "+a" (d) \
	: [skip] "d" (skip_), [skip2] "d" (skip2_) : "cc", "memory"); } while (0)
#endif
#define COPY1(h, s, d)	COPY(h, 1, s, d, CW_)
#define COPY3(h, s, d)	COPY(h, 3, s, d, CL_ CW_)
#define COPY4(h, s, d)	COPY(h, 4, s, d, CL_ CL_)
#else
/* STAMP in C: h rows of n words */
static void stamp_rows(i16 h, i16 n, const u8 *f, u8 *q, const u8 *d)
{
	for (; h; h--, f += RSTRIDE - 2 * n, q += RSTRIDE - 2 * n) {
		i16 k = n;

		for (; k > 1; k -= 2, f += 4, q += 4, d += 8)
			*(u32 *)q = (*(const u32 *)f & *(const u32 *)d) | *(const u32 *)(d + 4);
		if (k)
			*(u16 *)q = (*(const u16 *)f & *(const u16 *)d) | *(const u16 *)(d + 2), f += 2, q += 2, d += 4;
	}
}
/* ... and COPY */
static void copy_rows(i16 h, i16 n, const u16 *s, u16 *d)
{
	i16 k;

	for (; h; h--, s += RSTRIDE / 2, d += RSTRIDE / 2)
		for (k = 0; k < n; k++)
			d[k] = s[k];
}
#ifdef LISA
/* ... and from an odd byte */
static void stamp_bytes(i16 h, i16 n, const u8 *f, u8 *q, const u8 *d)
{
	i16 k, b;

	for (; h; h--, f += RSTRIDE - 2 * n, q += RSTRIDE - 2 * n)
		for (k = n; k > 0; k -= 2) {
			const i16 bytes = k > 1 ? 4 : 2;

			for (b = bytes; b; b--, q++, f++, d++)
				*q = (*f & d[0]) | d[bytes];
			d += bytes;
		}
}
#define BYTES2(h, f, q, d)	stamp_bytes(h, 2, f, q, d)
#define BYTES3(h, f, q, d)	stamp_bytes(h, 3, f, q, d)
#define BYTES4(h, f, q, d)	stamp_bytes(h, 4, f, q, d)
#endif
#define STAMP2(h, f, q, d)	stamp_rows(h, 2, f, q, d)
#define STAMP3(h, f, q, d)	stamp_rows(h, 3, f, q, d)
#define STAMP4(h, f, q, d)	stamp_rows(h, 4, f, q, d)
#define COPY1(h, s, d)	copy_rows(h, 1, s, d)
#define COPY3(h, s, d)	copy_rows(h, 3, s, d)
#define COPY4(h, s, d)	copy_rows(h, 4, s, d)
#endif

/* a picture onto a page, over what's in from there: the page itself, or bg */
static void stamp(u8 *page, const u8 *from, int slot, int x, int y)
{
	const struct pic *p = who[slot];
	const u8 *d;
	u8 *q;
	const u8 *f;
	i16 h = p->h, r;
	u16 words = ready_words[slot], off = 0, one = ready_size[slot];

	for (r = (x & (PLACES * APART_BY - 1)) / APART_BY; r; r--)
		off += one;
	d = ready[slot] + off;
	if (y < 0)	/* (a head over the top of the screen) */
		d += -y * 4 * words, h += y, y = 0;
	if (y + h > RROWS)
		h = RROWS - y;
	if (h <= 0)
		return;
#ifdef LISA
	q = row(page, y) + (x >> 3);
	f = from + (q - page);
	if (x & 8) {
		if (words == 3)
			BYTES3(h, f, q, d);
		else if (words == 4)
			BYTES4(h, f, q, d);
		else
			BYTES2(h, f, q, d);
		return;
	}
#else
	q = row(page, y) + ((x >> 4) << 1);
	f = from + (q - page);
#endif
	if (words == 3)
		STAMP3(h, f, q, d);
	else if (words == 4)
		STAMP4(h, f, q, d);
	else
		STAMP2(h, f, q, d);
}

/* bg back on a page: n 16-pixel columns from col, rows y up to (not with) end */
static void restore(u8 *page, i16 col, i16 n, i16 y, i16 end)
{
	u16 off;
	const u16 *s;
	u16 *d;
	i16 rows;

	if (y < 0)
		y = 0;
	if (end > RROWS)
		end = RROWS;
	rows = end - y;
	if (rows <= 0)
		return;
	off = ROFF(y) + (col << 1);
	s = (const u16 *)(bg + off);
	d = (u16 *)(page + off);
	if (n == 3)
		COPY3(rows, s, d);
	else if (n == 4)
		COPY4(rows, s, d);
	else if (n == 1)
		COPY1(rows, s, d);
	else
		do {
			i16 k;

			for (k = n; k; k--)
				*d++ = *s++;
			d += RSTRIDE / 2 - n, s += RSTRIDE / 2 - n;
		} while (--rows);
}

#ifdef LISA
/* that much of the working copy onto the screen. Within a row it's two words at a time, as most are four or
 * five across */
static void show(i16 col, i16 n, i16 y, i16 end)
{
	const u8 *s;
	u8 *d;
	i16 k;

	if (y < 0)
		y = 0;
	if (end > RROWS)
		end = RROWS;
	if (n > REDGE / 16 - col)
		n = REDGE / 16 - col;
	s = work + ROFF(y) + (col << 1);
	d = plat_page(0) + MUL(y, STRIDE) + (col << 1);
#ifdef __m68k__
	/* (the widths one that moves a little has) */
	end -= y;
	if (end <= 0)
		return;
	if (n == 3) {
		SHOW(end, 3, s, d, CL_ CW_);
		return;
	}
	if (n == 4) {
		SHOW(end, 4, s, d, CL_ CL_);
		return;
	}
	if (n == 5) {
		SHOW(end, 5, s, d, CL_ CL_ CW_);
		return;
	}
	y = 0;
#endif
	for (; y < end; y++, s += RSTRIDE - 2 * n, d += STRIDE - 2 * n) {
		for (k = n >> 1; k; k--, s += 4, d += 4)
			*(u32 *)d = *(const u32 *)s;
		if (n & 1)
			*(u16 *)d = *(const u16 *)s, s += 2, d += 2;
	}
}
#endif

/* a picture in its place: the 16-pixel columns it's in, and its rows */
struct at { i16 x, y, end, col, end_col, cols, slot, spare; };	/* (16 bytes: quick to count by) */
/* what each of the two pages has on it now, so that only what's different is drawn */
static struct was {
	struct at at[2][NSPR];	/* the latest, and the ones before */
	u8 latest;		/* which of those two is the latest */
	u8 n;			/* how many pictures; 0 for a clean page */
	u8 goals[2], period, secs;	/* the scoreboard, as it shows it */
	u8 msg;			/* the message over the ice */
	u8 on;			/* who's on the ice (see draw_game) */
	u8 pull;		/* the PULL GOALIE key is there */
	char clock[4];		/* each of the clock's numerals */
	u16 tries;		/* 1 + a shootout's tries so far */
	i16 my, mh;		/* the message's first row, and how many */
} was[2];

/* ---- messages over the ice ---- */

/* (from M_OUT on, they go in the middle; say has where the rest do) */
enum { M_NONE, M_PERIOD, M_DRAW, M_GOAL, M_BREAK, M_OVER, M_READY, M_TRIED, M_OUT, M_REPAIR };
/* (by G.period) */
static const char *const period_name[] = { "", "1ST PERIOD", "2ND PERIOD", "3RD PERIOD", "OVERTIME", "" };

/* which message the game calls for now */
static int message(void)
{
	switch (G.phase) {
	case PH_FACEOFF:
		if (G.out && G.left > SECS(1.6))
			return M_OUT;
		return G.clock >= PERIOD && G.left > SECS(1.8) ? M_PERIOD : M_DRAW;
	case PH_DRAW:
		return M_DRAW;
	case PH_GOAL:
		return M_GOAL;
	case PH_BREAK:
		return M_BREAK;
	case PH_OVER:
		return M_OVER;
	case PH_READY:
		return M_READY;
	case PH_TRIED:
		return M_TRIED;
	case PH_REPAIR:
		return M_REPAIR;
	}
	return M_NONE;
}

#define SIGN_X	160		/* (on a 32-pixel place, and 192 wide, so it copies fast) */
#define SIGN_W	192

/* draws a message into sign, whose first row is its top */
static void letter(int msg, int h)
{
	const int cx = SIGN_X + SIGN_W / 2;

	rect(sign, SIGN_X, 0, SIGN_X + SIGN_W, h, 1);
	frame(sign, SIGN_X + 2, 2, SIGN_X + SIGN_W - 2, h - 2, 1, 0);
	switch (msg) {
	case M_PERIOD:
		CENTERED(sign, cx, 11, period_name[G.period], 3, 0);
		CENTERED(sign, cx, 43, "YOU AGAINST THE CPU", 1, 0);
		break;
	case M_DRAW:
		/* the draw: the puck between your blade (below) and theirs */
		CENTERED(sign, cx, 7, G.phase == PH_FACEOFF ? "GET READY" : G.sweep ? (G.sweep_by == YOU ? "YOU WIN THE DRAW" : "THE CPU WINS IT") : "TAP SPACE! TAP TAP TAP!", 1, 0);
		RECT(sign, cx - 82, 27, cx + 82, 28, 0);
		RECT(sign, cx - 84, 18, cx - 80, 35, 0);
		RECT(sign, cx + 80, 18, cx + 84, 35, 0);
		TEXT(sign, cx - 86, 38, "YOU", 1, 0);
		TEXT(sign, cx + 69, 38, "CPU", 1, 0);
		break;
	case M_GOAL:
		if (G.six_seven) {		/* (say draws the numbers) */
			CENTERED(sign, cx, 48, "SIX... SEVEN!", 1, 0);
			break;
		}
		CENTERED(sign, cx, 8, "GOAL!", 5, 0);
		CENTERED(sign, cx, 48, G.events_goal == YOU ? (G.into_empty ? "YOU SCORE! EMPTY NET!" : "YOU SCORE!") :
			 G.into_empty ? "THE CPU SCORES. EMPTY NET!" : "THE CPU SCORES", 1, 0);
		break;
	case M_BREAK:
		CENTERED(sign, cx, G.period < 3 ? 14 : 11, G.period < 3 ? "INTERMISSION" : "TIED!", G.period < 3 ? 2 : 3, 0);
		CENTERED(sign, cx, 43, G.period < 3 ? "SPACE TO SKIP" : "SUDDEN DEATH OVERTIME", 1, 0);
		break;
	case M_OVER:
		CENTERED(sign, cx, 11, G.winner == YOU ? "YOU WIN!" : "CPU WINS", 3, 0);
		CENTERED(sign, cx, 43, "SPACE: PLAY AGAIN   Q: QUIT", 1, 0);
		break;
	case M_READY:
		if (!G.so_taken[YOU])
			CENTERED(sign, cx, 6, "SHOOTOUT!", 3, 0);
		else if (G.so_taken[CPU] >= ROUNDS)
			CENTERED(sign, cx, 13, "SUDDEN DEATH", 2, 0);
		else {
			static char round[] = "ROUND 1";

			round[6] = '1' + G.so_taken[CPU];
			CENTERED(sign, cx, 13, round, 2, 0);
		}
		if (!G.so_taken[YOU])
			CENTERED(sign, cx, 33, G.so == 1 ? "BEST OF 5" : "STILL TIED: BEST OF 5", 1, 0);
		CENTERED(sign, cx, 46, G.so_you ? "YOU SHOOT" : "YOU ARE IN GOAL", 1, 0);
		break;
	case M_TRIED:
		CENTERED(sign, cx, 14, G.so_out == SO_GOAL ? "GOAL!" : G.so_out == SO_SAVE ? "SAVE!" : "MISS", 5, 0);
		break;
	case M_OUT:
		CENTERED(sign, cx, 13, G.out == OUT_GAP ? "OUCH!" : "OVER THE GLASS!", G.out == OUT_GAP ? 3 : 2, 0);
		CENTERED(sign, cx, 43, G.out == OUT_GAP ? "OUT WHERE THE GLASS WAS" : "INTO THE CROWD", 1, 0);
		break;
	case M_REPAIR:
		CENTERED(sign, cx, 10, "BROKEN GLASS", 2, 0);
		CENTERED(sign, cx, 32, "NEW GLASS IS GOING IN", 1, 0);
		CENTERED(sign, cx, 45, "SPACE TO SKIP", 1, 0);
		break;
	}
}

/* which one of a message it is: a number for each that looks different */
static APART int which(int msg)
{
	switch (msg) {
	case M_DRAW:
		return (G.phase == PH_DRAW) + (G.sweep ? 2 + 2 * G.sweep_by : 0);
	case M_GOAL:
		return G.events_goal + 2 * G.into_empty + 4 * G.six_seven;
	case M_READY:
		return (G.so_taken[CPU] << 1 | G.so_you) + (G.so << 9);
	case M_TRIED:
		return G.so_out;
	case M_OVER:
		return G.winner;
	case M_OUT:
		return G.out;
	}
	return G.period;
}

/* a message onto page p. It's drawn into sign only when it changes, and copied from there; the draw's
 * marker and a goal's flashing go on top */
static APART void say(u8 *p, int msg, struct was *w)
{
	static int drawn;	/* (the message that's in sign) */
	int is = msg << 11 | which(msg);
	const int cx = SIGN_X + SIGN_W / 2;
	const u32 *s = (const u32 *)(sign + SIGN_X / 8);
	u32 *d;
	i16 h;

	/* (a shootout's are out of the way of the puck) */
	/* (and a face-off's isn't over its dot) */
	w->mh = msg == M_DRAW ? DOWN(50) : SIGN_H;
	w->my = msg >= M_OUT ? 142 : msg == M_DRAW ? ((G.dot.y > FX(R_CY)) != turned && G.dot.x != FX(R_CX) ? 74 : 226) : msg >= M_READY && G.so_you ? 214 : msg == M_READY ? 166 : 74;
	w->my = DOWN(w->my);
	if (is != drawn)
		letter(msg, w->mh), drawn = is;
	d = (u32 *)(row(p, w->my) + SIGN_X / 8);
	for (h = w->mh; h; h--) {
		d[0] = s[0], d[1] = s[1], d[2] = s[2], d[3] = s[3], d[4] = s[4], d[5] = s[5];
		d = (u32 *)((u8 *)d + RSTRIDE), s = (const u32 *)((const u8 *)s + RSTRIDE);
	}
	if (msg == M_DRAW && G.phase == PH_DRAW) {
		int x = cx - (int)((G.tug >> 12) * 74 >> 12);

		rect(p, x - 6, w->my + DOWN(22), x + 6, w->my + DOWN(33), 0);
		rect(p, x - 4, w->my + DOWN(24) + 1, x + 4, w->my + DOWN(31), 1);
	}
	if (msg == M_GOAL && G.six_seven) {
		/* up and down in turn, like weighing something */
		const int up = (G.left / 43) & 1;	/* (.72 of a second each) */

		text(p, cx - 42, w->my + DOWN(up ? 8 : 16), "6", 4, 0);
		text(p, cx + 22, w->my + DOWN(up ? 16 : 8), "7", 4, 0);
	} else if (msg == M_GOAL && !((G.left >> 3) & 1) && G.left >= 60)
		rect(p, cx - 76, w->my + DOWN(6), cx + 76, w->my + DOWN(45), 1);
}

/* ---- the scoreboard ---- */

/* 0 to 99 as text */
void number(char *s, int n)
{
	if (n > 9)
		*s++ = '0' + n / 10;
	*s++ = '0' + n % 10;
	*s = 0;
}

/* a shootout, where the clock was: a box for a goal, a cross for none, and an
 * empty box still to come. In sudden death, the latest four and the next */
static APART void tries(u8 *page)
{
	int side, i, k;

	RECT(page, 14, 158, 116, 192, 1);
	for (side = 0; side < 2; side++) {
		const int n = G.so_taken[side], y = 161 + side * 16, first = n < ROUNDS ? 0 : n - (ROUNDS - 1);

		TEXT(page, 18, y + 2, teams[pick.team[side]].code, 1, 0);
		for (i = 0; i < ROUNDS; i++) {
			const int x = 42 + i * 14, try = first + i;

			if (try >= n)
				FRAME(page, x, y, x + 11, y + 11, 1, 0);
			else if (G.so_marks[side] >> (n - 1 - try) & 1)
				RECT(page, x, y, x + 11, y + 11, 0);
			else
				for (k = 0; k < 10; k++) {
					RECT(page, x + k, y + k, x + k + 2, y + k + 1, 0);
					RECT(page, x + 9 - k, y + k, x + 11 - k, y + k + 1, 0);
				}
		}
	}
}

/* the scoreboard: only what is different from what this page shows */
static void score(u8 *page, struct was *w)
{
	char s[8];
	int i, secs = (G.clock + 59) / 60;

	for (i = 0; i < 2; i++)
		if (w->goals[i] != G.goals[i]) {
			w->goals[i] = G.goals[i];
			/* (past the crest: two figures sit a little to the right) */
			RECT(page, 48, 62 + i * 54, 112, 92 + i * 54, 1);
			number(s, G.goals[i]);
			lamps(page, s[1] ? 75 : 65, DOWN(62 + i * 54), s);
		}
	if (G.so) {
		if (w->tries != 1 + G.so_taken[YOU] + G.so_taken[CPU])
			w->tries = 1 + G.so_taken[YOU] + G.so_taken[CPU], tries(page);
	} else if (w->secs != secs) {
		w->secs = secs;
		s[0] = '0' + (secs >= 60), s[1] = ':';
		i = secs >= 60 ? 0 : secs;
		s[2] = '0' + i / 10, s[3] = '0' + i % 10, s[4] = 0;
		/* (only the numerals that change) */
		for (i = 0; i < 4; i++)
			if (w->clock[i] != s[i]) {
				w->clock[i] = s[i];
				lamp(page, 65 - 46 + i * 24, DOWN(160), s[i]);
			}
	}
	if (w->period != G.period) {
		w->period = G.period;
		RECT(page, 18, 196, 112, 212, 1);
		s[0] = 'P', s[1] = '0' + G.period, s[2] = 0;
		CENTERED(page, 65, 196, G.so ? "SO" : G.period >= OVERTIME ? "OT" : s, 2, 0);
	}
}

/* ---- a frame ---- */

static u8 stride_of[NSKATERS];		/* which of its two pictures each skater is on */
static pos last_at[NSKATERS];		/* ... and where it was when that changed */

/* where a thing at p on the rink goes on the screen: fills in a. lift moves it down by that many
 * pixels */
static inline __attribute__((always_inline)) void put(struct at *a, int slot, const pos *p, int lift)
{
	const struct pic *c = who[slot];
	i16 x = p->x >> 16, y = p->y >> 16;

	/* (times 3, in 16 bits; and the Lisa's rows times 2) */
	x = (u16)(x + (x >> 1)) >> 7;
#ifdef LISA
	y = (u16)y >> 7;
#else
	y = (u16)(y + (y >> 1)) >> 7;
#endif
	if (turned)
		x = RW - x, y = RH - y;
	x += RX - c->ax;
#ifdef LISA
	x &= ~1;			/* (where there's one ready) */
	if (x < RCOL * 8)		/* (all of it on the rink's picture) */
		x = RCOL * 8;
	if (x > REDGE - c->nb * 8)
		x = REDGE - c->nb * 8;
#endif
	a->x = x;
	a->y = y += RY + lift - c->ay;
	a->end = y + c->h;
	a->slot = slot;
	a->col = x >> 4;
	a->cols = ready_words[slot];
#ifdef LISA
	a->cols += x >> 3 & 1;		/* (it starts at any byte) */
#endif
	a->end_col = a->col + a->cols;
}

/* two pictures share some of the screen (by whole 16-pixel columns) */
static inline __attribute__((always_inline)) int meet(const struct at *a, const struct at *b)
{
	return a->y < b->end && b->y < a->end && a->col < b->end_col && b->col < a->end_col;
}

/* what o covers and a won't, put back */
static void leave(u8 *page, const struct at *o, const struct at *a)
{
	i16 y = o->y, end = o->end, left = a->col - o->col, right = o->col + o->cols - a->col - a->cols;

	if (!meet(o, a) || (PAGES == 1 && a->x & 8)) {	/* (that one doesn't fill its columns) */
		restore(page, o->col, o->cols, y, end);
		return;
	}
	if (y < a->y)
		restore(page, o->col, o->cols, y, a->y), y = a->y;
	if (end > a->end)
		restore(page, o->col, o->cols, a->end, end), end = a->end;
	if (left > 0)
		restore(page, o->col, left, y, end);
	if (right > 0)
		restore(page, a->col + a->cols, right, y, end);
}

#ifdef LISA
/* the stands under the PULL GOALIE key: kept (0), or put back (1) */
static void hide_key(int back)
{
	static u32 under[DOWN(42)][4];
	i16 y, k;

	key_shown = !back;
	for (y = 0; y < DOWN(42); y++) {
		u32 *q = (u32 *)(row(plat_page(0), DOWN(272) + y) + 48);

		for (k = 0; k < 4; k++)
			if (back)
				q[k] = under[y][k];
			else
				under[y][k] = q[k];
	}
}
#endif

/* one picture of the game on page pg, in this order: where everything is now; who is in front; what
 * each leaves behind, put back from bg; everything that moved, drawn; then the message and the
 * scoreboard. Both pages take turns, so "where it was" means two pictures ago */
void draw_game(int pg)
{
#ifdef LISA
	u8 *page = work;
#else
	u8 *page = plat_page(pg);
#endif
	struct was *w = &was[pg];
	struct at *const old = w->at[w->latest], *const now = w->at[w->latest ^= 1], *a, *o;
	struct at sign_at;
	static u8 order[NSPR];		/* (kept: it hardly changes) */
	u8 how[NSPR];
	int i, j, n = 0, msg = message();
#ifdef LISA
	i16 gone = 0, gone_h = 0;	/* the rows of a message that isn't there any more */
#endif
	const int arrow = G.side > 1 && !G.so;	/* (the arrow, always last) */
	int bare = -1, on;		/* (whoever's without a stick: the first, but for you under your arrow) */
	const int lift = DOWN(6), over = -DOWN(37);

	for (i = arrow; i < G.n; i++)
		if (G.m[i].bare) {
			bare = i;
			break;
		}
	on = G.n << 4 | (G.bits_left > 0) << 3 | (bare >= 0) << 2 | (G.net[YOU] == ON_BENCH) << 1 | (G.net[CPU] == ON_BENCH);

	ON_RINK();
	/* (the same ones in the same order, till a goalie's pulled or comes back:
	 * then from a clean page) */
	if (w->on != on) {
		for (i = 0; i < w->n; i++) {
			restore(page, old[i].col, old[i].cols, old[i].y, old[i].end);
#ifdef LISA
			show(old[i].col, old[i].cols, old[i].y, old[i].end);
#endif
		}
		w->n = 0;
		w->on = on;
	}
	for (i = 0; i < G.n; i++) {
		struct skater *s = &G.sk[i];

		/* (a stride each 4 units or so skated) */
		if (ABS(s->v.x) + ABS(s->v.y) < VEL(10))
			stride_of[i] = 0;
		else if (ABS(s->p.x - last_at[i].x) + ABS(s->p.y - last_at[i].y) > POS(5))
			stride_of[i] ^= 1, last_at[i] = s->p;
		put(&now[n++], s->side * 2 + stride_of[i], &s->p, lift);
	}
	for (i = 0; G.goalies && i < 2; i++)
		if (G.net[i] != ON_BENCH)
			put(&now[n++], S_GOALIE + i, &G.go[i].p, lift);
	put(&now[n++], S_PUCK, &G.pk, 0);
	if (G.bits_left)
		put(&now[n++], S_BITS, &G.bits, 0);
	if (bare >= 0)
		put(&now[n++], S_BARE, &G.sk[bare].p, over);
	if (arrow)	/* (over your head, and everyone's) */
		put(&now[n++], G.m[0].bare ? S_BARE : G.call ? S_HEY : S_ARROW, &G.sk[0].p, over);

	/* the ones farther down the screen in front, and the arrow over all */
	if (!w->n)
		for (i = 0; i < n; i++)
			order[i] = i;
	for (i = 1; i < n - arrow - (bare >= 0); i++) {
		const u8 k = order[i];
		const i16 end = now[k].end;

		for (j = i; j; j--) {
			const u8 p = order[j - 1];

			if (now[p].end < end || (now[p].end == end && p < k))
				break;
			order[j] = p;
		}
		order[j] = k;
	}
	/* how each is drawn: straight from bg, over where it was (0), or over
	 * what's there by then (1), if that has one drawn before it */
	for (i = 0; i < n; i++) {
		a = &now[order[i]];
		how[i] = 0;
		for (j = 0; j < i; j++)
			if (meet(a, &now[order[j]])) {
				how[i] = 1;
				break;
			}
	}
	sign_at.col = SIGN_X >> 4, sign_at.cols = SIGN_W >> 4, sign_at.end_col = sign_at.col + sign_at.cols;
	sign_at.y = DOWN(74), sign_at.end = DOWN(276) + 1;	/* (wherever it is) */
	if (w->msg != msg && w->msg) {
		restore(page, sign_at.col, sign_at.cols, w->my, w->my + w->mh);
#ifdef LISA
		gone = w->my, gone_h = w->mh;
#endif
	}
	/* what they leave behind, all before anyone's drawn */
	for (i = 0; w->n && i < n; i++) {
		const int k = order[i];

		a = &now[k], o = &old[k];
		if (how[i])
			restore(page, o->col, o->cols, o->y, o->end);
		else if (a->x != o->x || a->y != o->y || a->slot != o->slot)
			leave(page, o, a);
		else {
			/* it can stay (2), if nobody's over it or was, nor a message */
			for (j = 0; j < n && (j == k || (!meet(a, &old[j]) && !meet(a, &now[j]))); j++)
				;
			if (j == n && !((msg | w->msg) && meet(a, &sign_at)))
				how[i] = 2;
		}
	}
	for (i = 0; i < n; i++)
		if (how[i] != 2) {
			a = &now[order[i]];
			stamp(page, how[i] ? page : bg, a->slot, a->x, a->y);
		}
	if (msg)
		say(page, msg, w);
#ifdef LISA
	/* the screen's, all of it: where each is and was, and the message */
	for (i = 0; i < n; i++)
		if (how[i] != 2) {
			const int k = order[i];
			i16 col, end_col, y, end;

			a = &now[k], o = w->n ? &old[k] : a;
			col = a->col < o->col ? a->col : o->col;
			end_col = a->end_col > o->end_col ? a->end_col : o->end_col;
			y = a->y < o->y ? a->y : o->y;
			end = a->end > o->end ? a->end : o->end;
			show(col, end_col - col, y, end);
		}
	if (gone_h)
		show(sign_at.col, sign_at.cols, gone, gone + gone_h);
	if (msg)
		show(sign_at.col, sign_at.cols, w->my, w->my + w->mh);
	ON_SCREEN();
	page = plat_page(0);
#endif
	w->n = n;
	w->msg = msg;
	score(page, w);
	if (w->pull != can_pull()) {
		/* (only there while you can) */
		w->pull ^= 1;
#ifdef LISA
		hide_key(!w->pull);
#endif
		if (w->pull) {
			FRAME(page, 388, 272, 506, 314, 1, 0);
			key(page, 280, "G", "PULL GOALIE");
		}
#ifndef LISA
		else
			restore(page, 24, 8, 272, 314);
#endif
	}
}

/* bg onto a page, all of it (the Lisa: what draw_rink left to do), and nothing remembered of what was there */
void draw_page(int pg)
{
	struct was *w = &was[pg];
	int i;
#ifdef LISA
	u32 *d = (u32 *)(work + RCOL);
	const u32 *s = (const u32 *)(bg + RCOL);

	for (i = 0; i < RSTRIDE * RROWS / 4; i++)
		*d++ = *s++;
	show(RCOL / 2, RSTRIDE / 2, 0, RROWS);
	if (key_shown)
		hide_key(1);
#else
	u32 *d = (u32 *)plat_page(pg);
	const u32 *s = (const u32 *)bg;

	for (i = 0; i < STRIDE * SH / 4; i++)
		*d++ = *s++;
#endif
	w->n = w->msg = w->pull = w->tries = 0;
	w->goals[0] = w->goals[1] = w->secs = w->period = 255;
	for (i = 0; i < 4; i++)
		w->clock[i] = 0;
}

/* (once, at the start) */
int draw_open(void)
{
	if (!art_open())
		return 0;
#ifdef LISA
	bg = plat_mem(RSTRIDE * RROWS);
	work = plat_mem(RSTRIDE * RROWS);
	sign = plat_mem(RSTRIDE * SIGN_H);
	if (!bg || !work || !sign)
		return 0;
	bg -= RCOL, work -= RCOL, sign -= RCOL;
	return ready_open();
#else
	bg = plat_mem((u32)STRIDE * SH);
	sign = plat_mem(STRIDE * SIGN_H);
	return bg && sign && ready_open();
#endif
}
