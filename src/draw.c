/* SPDX-License-Identifier: GPL-2.0-only */
/* draw.c: see draw.h
 *
 * The rink, the boards and the panels are drawn once into bg. Each frame puts
 * bg back where the players were (on the page being drawn, two frames ago),
 * then draws them where they are (in one go, from bg, for one that's clear of
 * the others). Each player's picture is kept ready shifted
 * to all sixteen places in a word, so drawing one is only ANDs and ORs, 32
 * pixels at a time. (SMALL, for the Lisa's memory: to eight places, half the
 * size, and one that starts at an odd byte goes 8 pixels at a time.)
 */
/* (Nugget's build makes everything small; this file quick instead, for 5 KB, is
 * worth 2 pictures in 100. Only the whole file: a function by itself got slower) */
#if defined(__m68k__) && !defined(SMALL)
#pragma GCC optimize("O2")
#endif
#include "engine.h"
#include "draw.h"
#include "paint.h"
#include "font.h"

#define RX	130		/* the rink on the screen: 3 pixels to a rink unit */
#define RY	15
#define RW	252		/* (84 units by 104) */
#define RH	312

/* the pictures: not in the program, but read with it (plat_art; mkart.py has
 * the file's layout) */
#define NPICS	17
#define CREST	78		/* bytes of a team's crest and mark */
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
	return crests + TEAMS * CREST <= a + n;
}

u8 *bg;				/* the screen without anything that moves (paint.h) */
static u8 *sign;		/* the message over the ice, ready to copy */
#define SIGN_H	62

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
		const u8 *g = font + (*s < ' ' || *s > 'Z' ? 0 : *s - ' ') * 7;
		int r, c;

		if (size == 1) {
			u8 *q = row(p, y) + (x >> 3);

			for (r = 0; r < 7; r++, q += STRIDE) {
				u16 m = (u16)(g[r] << 8) >> (x & 7);

				if (v)
					q[0] |= m >> 8, q[1] |= m;
				else
					q[0] &= ~(m >> 8), q[1] &= ~m;
			}
			continue;
		}
		for (r = 0; r < 7; r++)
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

/* the scoreboard's numerals, of separate lamps, 3 pixels in every 4: 20 x 28.
 * (Whole rows at once, over whatever's there: the clock has one every second) */
static void lamp(u8 *p, int x, int y, char ch)
{
	const u8 *g = font + (ch - ' ') * 7;
	u8 *q = row(p, y) + (x >> 3);
	const u32 all = 0xFFFFF000 >> (x & 7);
	i16 r, c, k;

	for (r = 7; r; r--, g++) {
		u32 lit = 0;

		for (c = 0x08; c < 0x100; c <<= 1)	/* (its right-hand lamp first) */
			lit = lit >> 4 | (*g & c ? 0xE0000000 : 0);
		lit = all & ~(lit >> (x & 7));
		for (k = 4; k; k--, q += STRIDE) {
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

/* a ring r0 to r1 half pixels around a corner between pixels (a disk, if r0 is
 * 0), kept between rows top and bottom: row by row out from the middle */
static void ring(int cx, int cy, i16 r0, i16 r1, int v, int top, int bottom)
{
	i32 in = MUL(r0, r0), out = MUL(r1, r1);
	i16 y, a = r0 >> 1, b = r1 >> 1;	/* each edge's pixels from the middle */
	int k;

	for (y = 0; 2 * y + 1 < r1; y++) {
		i16 dy = 2 * y + 1;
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
	const i16 n = mark ? 7 : 16, wide = n * size;
	const u8 *c = crests + team * CREST + (mark ? 64 : 0);
	u8 *q = row(p, y) + (x >> 3);
	i16 r, k, i, j;

	rect(p, x - 2, y - 2, x + wide + 2, y + wide + 2, 0);
	for (r = 0; r < n; r++, c += mark ? 2 : 4)
		for (k = 0; k < size; k++, q += STRIDE) {
			/* (what each tone is on this row, from an even pixel) */
			const u8 odd = (r * size + k) & 1, tone[4] = { 0, odd ? 0 : 2, odd ? 2 : 1, 3 };
			u32 line = 0;
			i16 at = 0;

			for (i = 0; i < n; i++) {
				const u8 t = tone[c[i >> 2] >> (6 - 2 * (i & 3)) & 3];

				for (j = 0; j < size; j++, at++)
					line = line << 1 | (t >> (~at & 1) & 1);
			}
			line <<= 32 - wide;
			q[0] |= line >> (24 + (x & 7)), q[1] |= line >> (16 + (x & 7));
			q[2] |= line >> (8 + (x & 7)), q[3] |= line >> (x & 7);
			if (x & 7)
				q[4] |= line << (8 - (x & 7));
		}
}

/* ---- the rink ---- */

/* the stands: black, with a white dot two pixels square for about one seat in six. Always the same
 * ones, as the dice start from the same number */
void crowd(u8 *p)
{
	i16 x, y;
	u16 s = 1979;

	rect(p, 0, 0, SW, SH, 1);
	for (y = 0; y < SH - 1; y += 3)
		for (x = y & 1; x < SW - 1; x += 3) {
			s ^= s << 7, s ^= s >> 9, s ^= s << 8;
			if ((s & 63) < 10) {
				u8 *q = row(p, y) + (x >> 3);
				u16 m = ~((u16)0xC000 >> (x & 7));

				q[0] &= m >> 8, q[STRIDE] &= m >> 8;
				if ((x & 7) == 7)
					q[1] &= m, q[STRIDE + 1] &= m;
			}
		}
}

/* the boards' shape, m pixels in from the rink picture's edge: filled */
static void boards(int mx, int my, int r, int v)
{
	i16 in = r;
	int y, x0 = RX + mx, x1 = RX + RW - mx, y0 = RY + my, y1 = RY + RH - my;

	for (y = y0; y < y1; y++) {
		int k = y - y0 < y1 - 1 - y ? y - y0 : y1 - 1 - y;

		if (k < r) {
			i16 dy = 2 * (r - k) - 1;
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
	int y0 = RY + (top ? LINE_TOP - NET_DEPTH : LINE_BOT) * 3, y1 = y0 + NET_DEPTH * 3;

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
	frame(p, 398, y, 496, y + 26, 1, 0);
	rect(p, 399, y + 1, 495, y + 12, 0);
	text(p, 403, y + 3, k, 1, 1);
	text(p, 403, y + 15, does, 1, 0);
}

/* ---- the glass ---- */

static int turned;			/* the ends are switched */

#define PANE_H	12
#define PANE_N	6		/* bytes: 30 pixels, from any bit of a word */
static u8 pane_was[PANE_H][PANE_N];	/* what a broken one's gap is drawn over */
static u8 *pane_at;			/* ... and where, or 0 */

/* the broken pane behind a net, if there is one: what was there goes back first, so it can be called
 * again at any time */
void draw_pane(void)
{
	static const u8 edge[PANE_H] = { 0, 0, 3, 1, 5, 2, 6, 3, 1, 4, 0, 0 };
	int top = G.pane < 3, right = !(G.pane & 1), x, y, i, k;

	if (pane_at)
		for (i = 0; i < PANE_H; i++)
			for (k = 0; k < PANE_N; k++)
				pane_at[i * STRIDE + k] = pane_was[i][k];
	pane_at = 0;
	if (!G.pane)
		return;
	if (turned)
		top = !top, right = !right;
	x = RX + (right ? 133 : 89);		/* (29.5 or 44.5, by 3) */
	y = top ? RY + 3 : RY + RH - 3 - PANE_H;
	/* (from an even place: one compiler copies these bytes as words, which
	 * stops a 68000 from an odd one) */
	pane_at = row(bg, y) + (x >> 4 << 1);
	for (i = 0; i < PANE_H; i++)
		for (k = 0; k < PANE_N; k++)
			pane_was[i][k] = pane_at[i * STRIDE + k];
	/* gone, but for what sticks out of the frame at each end, and a few bits */
	for (i = 0; i < PANE_H; i++) {
		rect(bg, x + edge[i], y + i, x + 30 - edge[PANE_H - 1 - i], y + i + 1, i > 1 && i < 10);
		if (i % 3 == 2)
			rect(bg, x + 9 + (i * 5) % 13, y + i, x + 11 + (i * 5) % 13, y + i + 1, 0);
	}
}

/* the whole screen of a game but what moves, into bg */
void draw_rink(void)
{
	static const i8 spot[4][2] = { { 22, 24 }, { 62, 24 }, { 22, 80 }, { 62, 80 } };
	const int ix0 = RX + R_LEFT * 3, ix1 = RX + R_RIGHT * 3, cx = RX + R_CX * 3, cy = RY + R_CY * 3;
	int i;

	pane_at = 0;
	crowd(bg);
	/* the boards: a white cap, a black line, and the kick plate's dots */
	boards(3, 5, 42, 0);
	boards(5, 7, 41, 1);
	boards(7, 9, 40, 0);
	boards(9, 11, 38, 2);
	boards(11, 14, 37, 1);
	boards(12, 15, 36, 0);
	/* the lines */
	rect(bg, ix0, RY + 38 * 3 - 3, ix1, RY + 38 * 3 + 3, 2);
	rect(bg, ix0, RY + 66 * 3 - 3, ix1, RY + 66 * 3 + 3, 2);
	rect(bg, ix0, cy - 2, ix1, cy + 2, 1);
	rect(bg, ix0 + 3, RY + LINE_TOP * 3 - 1, ix1 - 3, RY + LINE_TOP * 3, 1);
	rect(bg, ix0 + 3, RY + LINE_BOT * 3, ix1 - 3, RY + LINE_BOT * 3 + 1, 1);
	ring(cx, cy, 0, 58, 0, 0, SH);
	ring(cx, cy, 58, 62, 2, 0, SH);
	ring(cx, cy, 56, 58, 1, 0, SH);
	ring(cx, cy, 0, 7, 1, 0, SH);
	for (i = 0; i < 4; i++) {
		int x = RX + spot[i][0] * 3, y = RY + spot[i][1] * 3;

		ring(x, y, 40, 42, 1, 0, SH);
		ring(x, y, 0, 7, 1, 0, SH);
	}
	ring(cx, RY + LINE_TOP * 3, 34, 36, 1, RY + LINE_TOP * 3, SH);
	ring(cx, RY + LINE_BOT * 3, 34, 36, 1, 0, RY + LINE_BOT * 3);
	net(1);
	net(0);

	/* the scoreboard, and the keys */
	frame(bg, 6, 40, 124, 262, 1, 0);
	frame(bg, 9, 43, 121, 259, 1, 0);
	for (i = 0; i < 2; i++) {
		centered(bg, 65, 50 + i * 54, teams[pick.team[i]].code, 1, 0);
		crest(bg, 27, 66 + i * 54, pick.team[i], 1, 0);
	}
	rect(bg, 14, 96, 116, 97, 0);
	rect(bg, 14, 150, 116, 151, 0);
	rect(bg, 14, 218, 116, 219, 0);
	centered(bg, 65, 228, game_name[G.side], 1, 0);
	centered(bg, 65, 242, level_name[G.level], 1, 0);
	i = G.side > 1 ? 262 : 228;
	frame(bg, 388, 40, 506, i, 1, 0);
	frame(bg, 391, 43, 503, i - 3, 1, 0);
	centered(bg, 447, 52, "KEYS", 1, 0);
	key(bg, 68, "ARROWS", "SKATE");
	key(bg, 98, "SPACE", G.side ? "SHOOT/POKE" : "SHOOT");
	if (G.side > 1) {
		key(bg, 128, "X", "PASS");
		key(bg, 158, "C", "PASS BACK");
		key(bg, 188, "P", "PAUSE");
		key(bg, 218, "Q", "QUIT");
		return;
	}
	key(bg, 128, "P", "PAUSE");
	key(bg, 158, "Q", "QUIT");
	centered(bg, 447, 198, G.side ? "HOLD SPACE FOR" : "STEER TO PICK", 1, 0);
	centered(bg, 447, 210, G.side ? "A SLAP SHOT" : "A CORNER", 1, 0);
}

/* ---- what moves ---- */

enum { NSPR = NSKATERS + 6 };	/* and two goalies, the puck, a broken stick, and a bubble and the arrow over heads */
/* the slots pictures are kept ready in: four for skaters (a side's two strides), then these */
enum { S_GOALIE = 4, S_PUCK = 6, S_ARROW, S_HEY, S_BITS, S_BARE, SLOTS };
static const u8 pics_for[2][6] = {	/* (in order: you x 2, the CPU x 2, your goalie, theirs) */
	{ 0, 1, 6, 7, 8, 11 }, { 2, 3, 4, 5, 9, 10 }
};
#ifdef SMALL
#define PLACES	8		/* how many places each picture is kept ready at */
#else
#define PLACES	16
#endif
static u8 *ready[SLOTS];		/* the pictures in use, each at all its places */
static u16 ready_size[SLOTS];		/* the bytes of one place */
static i16 ready_words[SLOTS];		/* ... and the words across it */
static const struct pic *who[SLOTS];	/* which picture it is */

/* words across a picture, wherever in its first one it starts */
static u16 pic_words(const struct pic *p) { return (p->nb * 8 + PLACES - 1 + 15) >> 4; }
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
	/* (then each is the one before, a pixel to the right) */
	for (s = 1; s < PLACES; s++)
		for (r = p->h; r; r--) {
			u8 keep = 0x80, black = 0;

			for (w = 0; w < words; w += 2) {
				i16 bytes = words - w > 1 ? 4 : 2;

				for (b = bytes; b; b--) {
					u8 m = from[0], k = from[bytes];

					q[0] = m >> 1 | keep;
					q[bytes] = k >> 1 | black;
					keep = m & 1 ? 0x80 : 0;
					black = k & 1 ? 0x80 : 0;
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
	i16 h_ = (h) - 1, skip_ = STRIDE - 2 * (one); \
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
#define COPY1(h, s, d)	COPY(h, 1, s, d, CW_)
#define COPY3(h, s, d)	COPY(h, 3, s, d, CL_ CW_)
#define COPY4(h, s, d)	COPY(h, 4, s, d, CL_ CL_)
#else
/* STAMP in C: h rows of n words */
static void stamp_rows(i16 h, i16 n, const u8 *f, u8 *q, const u8 *d)
{
	for (; h; h--, f += STRIDE - 2 * n, q += STRIDE - 2 * n) {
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

	for (; h; h--, s += STRIDE / 2, d += STRIDE / 2)
		for (k = 0; k < n; k++)
			d[k] = s[k];
}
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

	for (r = x & (PLACES - 1); r; r--)
		off += one;
	d = ready[slot] + off;
	if (y < 0)	/* (a head over the top of the screen) */
		d += -y * 4 * words, h += y, y = 0;
	if (y + h > SH)
		h = SH - y;
	if (h <= 0)
		return;
#ifdef SMALL
	q = row(page, y) + (x >> 3);
	f = from + (q - page);
	if (x & 8) {
		i16 w, b;

		do {
			for (w = words; w > 0; w -= 2) {
				i16 bytes = w > 1 ? 4 : 2;

				for (b = bytes; b; b--, q++, f++, d++)
					*q = (*f & d[0]) | d[bytes];
				d += bytes;
			}
			q += STRIDE - 2 * words, f += STRIDE - 2 * words;
		} while (--h);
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
	if (end > SH)
		end = SH;
	rows = end - y;
	if (rows <= 0)
		return;
	off = ((u16)y << 6) + (col << 1);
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
			d += STRIDE / 2 - n, s += STRIDE / 2 - n;
		} while (--rows);
}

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
		centered(sign, cx, 11, period_name[G.period], 3, 0);
		centered(sign, cx, 43, "YOU AGAINST THE CPU", 1, 0);
		break;
	case M_DRAW:
		/* the draw: the puck between your blade (below) and theirs */
		centered(sign, cx, 7, G.phase == PH_FACEOFF ? "GET READY" : G.sweep ? (G.sweep_by == YOU ? "YOU WIN THE DRAW" : "THE CPU WINS IT") : "TAP SPACE! TAP TAP TAP!", 1, 0);
		rect(sign, cx - 82, 27, cx + 82, 28, 0);
		rect(sign, cx - 84, 18, cx - 80, 35, 0);
		rect(sign, cx + 80, 18, cx + 84, 35, 0);
		text(sign, cx - 86, 38, "YOU", 1, 0);
		text(sign, cx + 69, 38, "CPU", 1, 0);
		break;
	case M_GOAL:
		if (G.six_seven) {		/* (say draws the numbers) */
			centered(sign, cx, 48, "SIX... SEVEN!", 1, 0);
			break;
		}
		centered(sign, cx, 8, "GOAL!", 5, 0);
		centered(sign, cx, 48, G.events_goal == YOU ? (G.into_empty ? "YOU SCORE! EMPTY NET!" : "YOU SCORE!") :
			 G.into_empty ? "THE CPU SCORES. EMPTY NET!" : "THE CPU SCORES", 1, 0);
		break;
	case M_BREAK:
		centered(sign, cx, G.period < 3 ? 14 : 11, G.period < 3 ? "INTERMISSION" : "TIED!", G.period < 3 ? 2 : 3, 0);
		centered(sign, cx, 43, G.period < 3 ? "SPACE TO SKIP" : "SUDDEN DEATH OVERTIME", 1, 0);
		break;
	case M_OVER:
		centered(sign, cx, 11, G.winner == YOU ? "YOU WIN!" : "CPU WINS", 3, 0);
		centered(sign, cx, 43, "SPACE: PLAY AGAIN   Q: QUIT", 1, 0);
		break;
	case M_READY:
		if (!G.so_taken[YOU])
			centered(sign, cx, 6, "SHOOTOUT!", 3, 0);
		else if (G.so_taken[CPU] >= ROUNDS)
			centered(sign, cx, 13, "SUDDEN DEATH", 2, 0);
		else {
			static char round[] = "ROUND 1";

			round[6] = '1' + G.so_taken[CPU];
			centered(sign, cx, 13, round, 2, 0);
		}
		if (!G.so_taken[YOU])
			centered(sign, cx, 33, G.so == 1 ? "BEST OF 5" : "STILL TIED: BEST OF 5", 1, 0);
		centered(sign, cx, 46, G.so_you ? "YOU SHOOT" : "YOU ARE IN GOAL", 1, 0);
		break;
	case M_TRIED:
		centered(sign, cx, 14, G.so_out == SO_GOAL ? "GOAL!" : G.so_out == SO_SAVE ? "SAVE!" : "MISS", 5, 0);
		break;
	case M_OUT:
		centered(sign, cx, 13, G.out == OUT_GAP ? "OUCH!" : "OVER THE GLASS!", G.out == OUT_GAP ? 3 : 2, 0);
		centered(sign, cx, 43, G.out == OUT_GAP ? "OUT WHERE THE GLASS WAS" : "INTO THE CROWD", 1, 0);
		break;
	case M_REPAIR:
		centered(sign, cx, 10, "BROKEN GLASS", 2, 0);
		centered(sign, cx, 32, "NEW GLASS IS GOING IN", 1, 0);
		centered(sign, cx, 45, "SPACE TO SKIP", 1, 0);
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
	w->my = msg >= M_OUT ? 142 : msg == M_DRAW ? ((G.dot.y > FX(R_CY)) != turned && G.dot.x != FX(R_CX) ? 74 : 226) : msg >= M_READY && G.so_you ? 214 : msg == M_READY ? 166 : 74;
	w->mh = msg == M_DRAW ? 50 : SIGN_H;
	if (is != drawn)
		letter(msg, w->mh), drawn = is;
	d = (u32 *)(row(p, w->my) + SIGN_X / 8);
	for (h = w->mh; h; h--) {
		d[0] = s[0], d[1] = s[1], d[2] = s[2], d[3] = s[3], d[4] = s[4], d[5] = s[5];
		d += STRIDE / 4, s += STRIDE / 4;
	}
	if (msg == M_DRAW && G.phase == PH_DRAW) {
		int x = cx - (int)((G.tug >> 12) * 74 >> 12);

		rect(p, x - 6, w->my + 22, x + 6, w->my + 33, 0);
		rect(p, x - 4, w->my + 24, x + 4, w->my + 31, 1);
	}
	if (msg == M_GOAL && G.six_seven) {
		/* up and down in turn, like weighing something */
		const int up = (G.left / 43) & 1;	/* (.72 of a second each) */

		text(p, cx - 42, w->my + (up ? 8 : 16), "6", 4, 0);
		text(p, cx + 22, w->my + (up ? 16 : 8), "7", 4, 0);
	} else if (msg == M_GOAL && !((G.left >> 3) & 1) && G.left >= 60)
		rect(p, cx - 76, w->my + 6, cx + 76, w->my + 45, 1);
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

	rect(page, 14, 158, 116, 192, 1);
	for (side = 0; side < 2; side++) {
		const int n = G.so_taken[side], y = 161 + side * 16, first = n < ROUNDS ? 0 : n - (ROUNDS - 1);

		text(page, 18, y + 2, teams[pick.team[side]].code, 1, 0);
		for (i = 0; i < ROUNDS; i++) {
			const int x = 42 + i * 14, try = first + i;

			if (try >= n)
				frame(page, x, y, x + 11, y + 11, 1, 0);
			else if (G.so_marks[side] >> (n - 1 - try) & 1)
				rect(page, x, y, x + 11, y + 11, 0);
			else
				for (k = 0; k < 10; k++) {
					rect(page, x + k, y + k, x + k + 2, y + k + 1, 0);
					rect(page, x + 9 - k, y + k, x + 11 - k, y + k + 1, 0);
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
			rect(page, 48, 62 + i * 54, 112, 92 + i * 54, 1);
			number(s, G.goals[i]);
			lamps(page, s[1] ? 75 : 65, 62 + i * 54, s);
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
				lamp(page, 65 - 46 + i * 24, 160, s[i]);
			}
	}
	if (w->period != G.period) {
		w->period = G.period;
		rect(page, 18, 196, 112, 212, 1);
		s[0] = 'P', s[1] = '0' + G.period, s[2] = 0;
		centered(page, 65, 196, G.so ? "SO" : G.period >= OVERTIME ? "OT" : s, 2, 0);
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

	/* (times 3, in 16 bits) */
	x = (u16)(x + (x >> 1)) >> 7, y = (u16)(y + (y >> 1)) >> 7;
	if (turned)
		x = RW - x, y = RH - y;
	a->x = x += RX - c->ax;
	a->y = y += RY + lift - c->ay;
	a->end = y + c->h;
	a->slot = slot;
	a->col = x >> 4;
	a->cols = ready_words[slot];
#ifdef SMALL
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

	if (!meet(o, a) || (PLACES == 8 && a->x & 8)) {	/* (that one doesn't fill its columns) */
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

/* one picture of the game on page pg, in this order: where everything is now; who is in front; what
 * each leaves behind, put back from bg; everything that moved, drawn; then the message and the
 * scoreboard. Both pages take turns, so "where it was" means two pictures ago */
void draw_game(int pg)
{
	u8 *page = plat_page(pg);
	struct was *w = &was[pg];
	struct at *const old = w->at[w->latest], *const now = w->at[w->latest ^= 1], *a, *o;
	struct at sign_at;
	static u8 order[NSPR];		/* (kept: it hardly changes) */
	u8 how[NSPR];
	int i, j, n = 0, msg = message();
	const int arrow = G.side > 1 && !G.so;	/* (the arrow, always last) */
	int bare = -1, on;		/* (whoever's without a stick: the first, but for you under your arrow) */

	for (i = arrow; i < G.n; i++)
		if (G.m[i].bare) {
			bare = i;
			break;
		}
	on = G.n << 4 | (G.bits_left > 0) << 3 | (bare >= 0) << 2 | (G.net[YOU] == ON_BENCH) << 1 | (G.net[CPU] == ON_BENCH);

	/* (the same ones in the same order, till a goalie's pulled or comes back:
	 * then from a clean page) */
	if (w->on != on) {
		for (i = 0; i < w->n; i++)
			restore(page, old[i].col, old[i].cols, old[i].y, old[i].end);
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
		put(&now[n++], s->side * 2 + stride_of[i], &s->p, 6);
	}
	for (i = 0; G.goalies && i < 2; i++)
		if (G.net[i] != ON_BENCH)
			put(&now[n++], S_GOALIE + i, &G.go[i].p, 6);
	put(&now[n++], S_PUCK, &G.pk, 0);
	if (G.bits_left)
		put(&now[n++], S_BITS, &G.bits, 0);
	if (bare >= 0)
		put(&now[n++], S_BARE, &G.sk[bare].p, -37);
	if (arrow)	/* (over your head, and everyone's) */
		put(&now[n++], G.m[0].bare ? S_BARE : G.call ? S_HEY : S_ARROW, &G.sk[0].p, -37);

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
	sign_at.y = 74, sign_at.end = 276;	/* (wherever it is) */
	if (w->msg != msg && w->msg)
		restore(page, sign_at.col, sign_at.cols, w->my, w->my + w->mh);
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
	w->n = n;
	if (msg)
		say(page, msg, w);
	w->msg = msg;
	score(page, w);
	if (w->pull != can_pull()) {
		/* (only there while you can) */
		w->pull ^= 1;
		if (w->pull) {
			frame(page, 388, 272, 506, 314, 1, 0);
			key(page, 280, "G", "PULL GOALIE");
		} else
			restore(page, 24, 8, 272, 314);
	}
}

/* bg onto a page, all of it, and nothing remembered of what was there */
void draw_page(int pg)
{
	struct was *w = &was[pg];
	u32 *d = (u32 *)plat_page(pg);
	const u32 *s = (const u32 *)bg;
	int i;

	for (i = 0; i < STRIDE * SH / 4; i++)
		*d++ = *s++;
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
	bg = plat_mem((u32)STRIDE * SH);
	sign = plat_mem(STRIDE * SIGN_H);
	return bg && sign && ready_open();
}
