/* draw.c: see draw.h
 *
 * The rink, the boards and the panels are drawn once into bg. Each frame puts
 * bg back where the players were (on the page being drawn, two frames ago),
 * then draws them where they are. Each player's picture is kept ready shifted
 * to all sixteen places in a word, so drawing one is only ANDs and ORs, 32
 * pixels at a time. (SMALL, for the Lisa's memory: to eight places, half the
 * size, and one that starts at an odd byte goes 8 pixels at a time.)
 */
#include "engine.h"
#include "draw.h"
#include "art.h"

#define RX	130		/* the rink on the screen: 3 pixels to a rink unit */
#define RY	15
#define RW	252
#define RH	312

static u8 *bg;
static u8 *sign;		/* the message over the ice, ready to copy */
#define SIGN_H	62

/* ---- plain drawing, for what's drawn once ---- */

static u8 *row(u8 *p, int y) { return p + ((u16)y << 6); }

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

/* x0..x1-1, y0..y1-1; v: 0 white, 1 black, 2 a dot pattern */
static void rect(u8 *p, int x0, int y0, int x1, int y1, int v)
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

static void frame(u8 *p, int x0, int y0, int x1, int y1, int in, int edge)
{
	rect(p, x0, y0, x1, y1, edge);
	rect(p, x0 + 1, y0 + 1, x1 - 1, y1 - 1, in);
}

/* words, in Bit Rink's 5 x 7 letters, size times as big */
static void text(u8 *p, int x, int y, const char *s, int size, int v)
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

static int width(const char *s, int size)
{
	int n = 0;

	while (*s++)
		n += 6 * size;
	return n - size;
}

static void centered(u8 *p, int cx, int y, const char *s, int size, int v)
{
	text(p, cx - (width(s, size) >> 1), y, s, size, v);
}

/* the scoreboard's numerals, of separate lamps */
static void lamps(u8 *p, int cx, int y, const char *s, int size)
{
	int x = cx - (width(s, size) >> 1);

	for (; *s; s++, x += 6 * size) {
		const u8 *g = font + (*s - ' ') * 7;
		int r, c;

		for (r = 0; r < 7; r++)
			for (c = 0; c < 5; c++)
				if (g[r] & 0x80 >> c)
					rect(p, x + c * size, y + r * size, x + (c + 1) * size - 1, y + (r + 1) * size - 1, 0);
	}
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

/* ---- the rink ---- */

static void crowd(u8 *p)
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

static void key(int y, const char *k, const char *does)
{
	frame(bg, 398, y, 496, y + 26, 1, 0);
	rect(bg, 399, y + 1, 495, y + 12, 0);
	text(bg, 403, y + 3, k, 1, 1);
	text(bg, 403, y + 15, does, 1, 0);
}

void draw_rink(void)
{
	static const i8 spot[4][2] = { { 22, 24 }, { 62, 24 }, { 22, 80 }, { 62, 80 } };
	static const char *const levels[] = { "ROOKIE", "PRO", "LEGEND" };
	const int ix0 = RX + R_LEFT * 3, ix1 = RX + R_RIGHT * 3, cx = RX + R_CX * 3, cy = RY + R_CY * 3;
	int i;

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
	centered(bg, 65, 50, "YOU", 1, 0);
	centered(bg, 65, 104, "CPU", 1, 0);
	rect(bg, 14, 96, 116, 97, 0);
	rect(bg, 14, 150, 116, 151, 0);
	rect(bg, 14, 218, 116, 219, 0);
	centered(bg, 65, 228, G.n > 2 ? "2 ON 2" : "1 ON 1", 1, 0);
	centered(bg, 65, 242, levels[G.level], 1, 0);
	i = G.n > 2 ? 262 : 228;
	frame(bg, 388, 40, 506, i, 1, 0);
	frame(bg, 391, 43, 503, i - 3, 1, 0);
	centered(bg, 447, 52, "KEYS", 1, 0);
	key(68, "ARROWS", "SKATE");
	key(98, "SPACE", "SHOOT/POKE");
	if (G.n > 2) {
		key(128, "X", "PASS");
		key(158, "C", "PASS BACK");
		key(188, "P", "PAUSE");
		key(218, "Q", "QUIT");
		return;
	}
	key(128, "P", "PAUSE");
	key(158, "Q", "QUIT");
	centered(bg, 447, 198, "HOLD SPACE FOR", 1, 0);
	centered(bg, 447, 210, "A SLAP SHOT", 1, 0);
}

/* ---- what moves ---- */

enum { NSPR = 8 };	/* four skaters, two goalies, the puck, and the arrow over you */
enum { S_GOALIE = 4, S_PUCK = 6, S_ARROW, S_HEY, SLOTS };
static const u8 pics_for[2][6] = {	/* (in order: you x 2, the CPU x 2, your goalie, theirs) */
	{ 0, 1, 6, 7, 8, 11 }, { 2, 3, 4, 5, 9, 10 }
};
#ifdef SMALL
#define PLACES	8
#else
#define PLACES	16
#endif
static u8 *ready[SLOTS];		/* the pictures in use, each at all its places */
static u16 ready_size[SLOTS];
static const struct pic *who[SLOTS];
static int turned;

/* words across a picture, wherever in its first one it starts */
static u16 pic_words(const struct pic *p) { return (p->nb * 8 + PLACES - 1 + 15) >> 4; }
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
		if (!ready[i])
			return 0;
	}
	return 1;
}

void draw_sides(int switched)
{
	int i;

	turned = switched;
	for (i = 0; i < 6; i++)
		get_ready(i, pics_for[switched][i]);
	for (; i < SLOTS; i++)
		get_ready(i, i + 6);
}

static void stamp(u8 *page, int slot, int x, int y)
{
	const struct pic *p = who[slot];
	const u8 *d;
	u8 *q;
	i16 h = p->h, r;
	u16 words = pic_words(p), off = 0, one = ready_size[slot];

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
	if (x & 8) {
		i16 w, b;

		do {
			for (w = words; w > 0; w -= 2) {
				i16 bytes = w > 1 ? 4 : 2;

				for (b = bytes; b; b--, q++, d++)
					*q = (*q & d[0]) | d[bytes];
				d += bytes;
			}
			q += STRIDE - 2 * words;
		} while (--h);
		return;
	}
#else
	q = row(page, y) + ((x >> 4) << 1);
#endif
	/* (the widths there are, each written out: this is where the time goes) */
#define TWO	*(u32 *)q = (*(u32 *)q & *(const u32 *)d) | *(const u32 *)(d + 4); q += 4; d += 8;
	if (words == 3)
		do {
			TWO
			*(u16 *)q = (*(u16 *)q & *(const u16 *)d) | *(const u16 *)(d + 2);
			d += 4;
			q += STRIDE - 4;
		} while (--h);
	else if (words == 4)
		do {
			TWO TWO
			q += STRIDE - 8;
		} while (--h);
	else
		do {
			TWO
			q += STRIDE - 4;
		} while (--h);
#undef TWO
}

/* bg back on a page: rows y..y+h-1, the 16-pixel columns that x..x+w-1 is in */
static void restore(u8 *page, int x, int y, int w, int h)
{
	u16 off, n;
	const u16 *s;
	u16 *d;
	i16 rows;

	if (y < 0)
		h += y, y = 0;
	if (y + h > SH)
		h = SH - y;
	if (h <= 0)
		return;
	rows = h;
	off = ((u16)y << 6) + ((x >> 4) << 1);
	n = ((x + w - 1) >> 4) - (x >> 4) + 1;
	s = (const u16 *)(bg + off);
	d = (u16 *)(page + off);
	if (n == 3)
		do {
			*(u32 *)d = *(const u32 *)s;
			d += 2, s += 2;
			*d = *s;
			d += STRIDE / 2 - 2, s += STRIDE / 2 - 2;
		} while (--rows);
	else if (n == 4)
		do {
			*(u32 *)d = *(const u32 *)s;
			d += 2, s += 2;
			*(u32 *)d = *(const u32 *)s;
			d += STRIDE / 2 - 2, s += STRIDE / 2 - 2;
		} while (--rows);
	else
		do {
			u16 k;

			for (k = 0; k < n; k++)
				d[k] = s[k];
			d += STRIDE / 2, s += STRIDE / 2;
		} while (--rows);
}

struct at { i16 x, y; u8 w, h, slot, stay; };
static struct was {
	struct at at[NSPR];
	u8 n, goals[2], period, secs, msg;
	i16 my, mh;
} was[2];

/* ---- messages over the ice ---- */

enum { M_NONE, M_PERIOD, M_DRAW, M_GOAL, M_BREAK, M_OVER };
static const char *const period_name[] = { "", "1ST PERIOD", "2ND PERIOD", "3RD PERIOD", "OVERTIME" };

static int message(void)
{
	switch (G.phase) {
	case PH_FACEOFF:
		return G.clock >= PERIOD && G.left > SECS(1.8) ? M_PERIOD : M_DRAW;
	case PH_DRAW:
		return M_DRAW;
	case PH_GOAL:
		return M_GOAL;
	case PH_BREAK:
		return M_BREAK;
	case PH_OVER:
		return M_OVER;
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
		centered(sign, cx, 8, "GOAL!", 5, 0);
		centered(sign, cx, 48, G.events_goal == YOU ? "YOU SCORE!" : "THE CPU SCORES", 1, 0);
		break;
	case M_BREAK:
		centered(sign, cx, G.period < 3 ? 14 : 11, G.period < 3 ? "INTERMISSION" : "TIED!", G.period < 3 ? 2 : 3, 0);
		centered(sign, cx, 43, G.period < 3 ? "SPACE TO SKIP" : "SUDDEN DEATH OVERTIME", 1, 0);
		break;
	case M_OVER:
		centered(sign, cx, 11, G.winner == YOU ? "YOU WIN!" : G.winner == CPU ? "CPU WINS" : "A TIE", 3, 0);
		centered(sign, cx, 43, "SPACE: PLAY AGAIN   Q: QUIT", 1, 0);
		break;
	}
}

static void say(u8 *p, int msg, struct was *w)
{
	static int drawn;
	int is = msg << 4 | (msg == M_DRAW ? (G.phase == PH_DRAW) + (G.sweep ? 2 + 2 * G.sweep_by : 0) : msg == M_GOAL ? G.events_goal : G.period);
	const int cx = SIGN_X + SIGN_W / 2;
	const u32 *s = (const u32 *)(sign + SIGN_X / 8);
	u32 *d;
	i16 h;

	w->my = msg == M_DRAW ? 226 : 74;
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

		rect(p, x - 6, 226 + 22, x + 6, 226 + 33, 0);
		rect(p, x - 4, 226 + 24, x + 4, 226 + 31, 1);
	}
	if (msg == M_GOAL && !((G.left >> 3) & 1) && G.left >= 60)
		rect(p, cx - 76, w->my + 6, cx + 76, w->my + 45, 1);
}

/* ---- the scoreboard ---- */

static void number(char *s, int n)
{
	if (n > 9)
		*s++ = '0' + n / 10;
	*s++ = '0' + n % 10;
	*s = 0;
}

static void score(u8 *page, struct was *w)
{
	char s[8];
	int i, secs = (G.clock + 59) / 60;

	for (i = 0; i < 2; i++)
		if (w->goals[i] != G.goals[i]) {
			w->goals[i] = G.goals[i];
			rect(page, 18, 62 + i * 54, 112, 92 + i * 54, 1);
			number(s, G.goals[i]);
			lamps(page, 65, 62 + i * 54, s, 4);
		}
	if (w->secs != secs) {
		w->secs = secs;
		rect(page, 18, 160, 112, 190, 1);
		s[0] = '0' + (secs >= 60), s[1] = ':';
		i = secs >= 60 ? 0 : secs;
		s[2] = '0' + i / 10, s[3] = '0' + i % 10, s[4] = 0;
		lamps(page, 65, 160, s, 4);
	}
	if (w->period != G.period) {
		w->period = G.period;
		rect(page, 18, 196, 112, 212, 1);
		s[0] = 'P', s[1] = '0' + G.period, s[2] = 0;
		centered(page, 65, 196, G.period >= OVERTIME ? "OT" : s, 2, 0);
	}
}

/* ---- a frame ---- */

static u8 stride_of[NSKATERS];
static pos last_at[NSKATERS];

static int put(struct at *a, int slot, const pos *p, int lift)
{
	const struct pic *c = who[slot];
	i16 x = MUL(p->x >> 16, 3) >> 8, y = MUL(p->y >> 16, 3) >> 8;

	if (turned)
		x = RW - x, y = RH - y;
	a->x = RX + x - c->ax;
	a->y = RY + y + lift - c->ay;
	a->w = (c->nb + 1) << 3;	/* (shifted, it reaches into one more byte) */
	a->h = c->h;
	a->slot = slot;
	return 1;
}

/* one that hasn't moved has to be drawn again if another was, or will be, over it */
static int disturbs(const struct at *a, i16 x, i16 y, i16 w, i16 h)
{
	/* (16 to spare each side: what's put back goes by whole words) */
	return a->stay && a->y < y + h && y < a->y + a->h && a->x - 16 < x + w && x - 16 < a->x + a->w;
}

/* which of them are on this page already, in the same place, and can stay */
static void who_stays(const struct was *w, struct at *old, struct at *now, int n)
{
	int i, j, again;

	for (i = 0; i < n; i++)
		now[i].stay = 0;
	for (j = 0; j < w->n; j++) {
		old[j].stay = 0;
		for (i = 0; i < n; i++)
			if (now[i].slot == old[j].slot && now[i].x == old[j].x && now[i].y == old[j].y)
				old[j].stay = now[i].stay = 1;
	}
	do {
		again = 0;
		for (i = 0; i < n; i++) {
			if (!now[i].stay)
				continue;
			for (j = 0; j < n && now[i].stay; j++)
				if (!now[j].stay && disturbs(&now[i], now[j].x, now[j].y, now[j].w, now[j].h))
					now[i].stay = 0;
			for (j = 0; j < w->n && now[i].stay; j++)
				if (!old[j].stay && disturbs(&now[i], old[j].x, old[j].y, old[j].w, old[j].h))
					now[i].stay = 0;
			if (w->msg && disturbs(&now[i], SIGN_X, w->my, SIGN_W, w->mh))
				now[i].stay = 0;
			if (now[i].stay)
				continue;
			again = 1;
			for (j = 0; j < w->n; j++)
				if (old[j].slot == now[i].slot && old[j].x == now[i].x && old[j].y == now[i].y)
					old[j].stay = 0;
		}
	} while (again);
}

void draw_game(int pg)
{
	u8 *page = plat_page(pg);
	struct was *w = &was[pg];
	struct at now[NSPR];
	int i, j, n = 0, msg = message();

	for (i = 0; i < G.n; i++) {
		struct skater *s = &G.sk[i];

		/* (a stride each 4 units or so skated) */
		if (ABS(s->v.x) + ABS(s->v.y) < VEL(10))
			stride_of[i] = 0;
		else if (ABS(s->p.x - last_at[i].x) + ABS(s->p.y - last_at[i].y) > POS(5))
			stride_of[i] ^= 1, last_at[i] = s->p;
		n += put(&now[n], s->side * 2 + stride_of[i], &s->p, 6);
	}
	for (i = 0; G.goalies && i < 2; i++)
		n += put(&now[n], S_GOALIE + i, &G.go[i].p, 6);
	n += put(&now[n], S_PUCK, &G.pk, 0);
	/* the ones farther down the screen in front */
	for (i = 1; i < n; i++) {
		struct at t = now[i];

		for (j = i; j && now[j - 1].y + now[j - 1].h > t.y + t.h; j--)
			now[j] = now[j - 1];
		now[j] = t;
	}
	if (G.n > 2)	/* (over your head, and everyone's) */
		n += put(&now[n], G.call ? S_HEY : S_ARROW, &G.sk[0].p, -35);
	who_stays(w, w->at, now, n);
	for (i = 0; i < w->n; i++)
		if (!w->at[i].stay)
			restore(page, w->at[i].x, w->at[i].y, w->at[i].w, w->at[i].h);
	if (w->msg)
		restore(page, SIGN_X, w->my, SIGN_W, w->mh);
	for (i = 0; i < n; i++) {
		if (!now[i].stay)
			stamp(page, now[i].slot, now[i].x, now[i].y);
		w->at[i] = now[i];
	}
	w->n = n;
	if (msg)
		say(page, msg, w);
	w->msg = msg;
	score(page, w);
}

void draw_page(int pg)
{
	struct was *w = &was[pg];
	u32 *d = (u32 *)plat_page(pg);
	const u32 *s = (const u32 *)bg;
	int i;

	for (i = 0; i < STRIDE * SH / 4; i++)
		*d++ = *s++;
	w->n = w->msg = 0;
	w->goals[0] = w->goals[1] = w->secs = w->period = 255;
}

void draw_choices(int side, int level)
{
	static const char *const names[] = { "ROOKIE", "PRO", "LEGEND" };
	int i, pg;

	for (pg = 0; pg < 2; pg++) {
		for (i = 1; i < 3; i++) {
			int x = 112 + (i - 1) * 147;

			frame(plat_page(pg), x, 134, x + 141, 166, i != side, 0);
			centered(plat_page(pg), x + 70, 143, i == 1 ? "1 ON 1" : "2 ON 2", 2, i == side);
		}
		for (i = 0; i < 3; i++) {
			int x = 112 + i * 98;

			frame(plat_page(pg), x, 172, x + 92, 204, i != level, 0);
			centered(plat_page(pg), x + 46, 181, names[i], 2, i == level);
		}
	}
}

void draw_menu(int side, int level)
{
	int pg;

	crowd(bg);
	frame(bg, 96, 40, 416, 110, 1, 0);
	frame(bg, 99, 43, 413, 107, 1, 0);
	centered(bg, 256, 52, "BIT RINK", 5, 0);
	centered(bg, 256, 94, "A RETRO HOCKEY GAME", 1, 0);
	frame(bg, 96, 118, 416, 250, 1, 0);
	centered(bg, 256, 216, "ARROWS TO CHOOSE, SPACE TO PLAY", 1, 0);
	centered(bg, 256, 232, "Q TO QUIT", 1, 0);
	for (pg = 0; pg < 2; pg++)
		draw_page(pg);
	draw_choices(side, level);
}

int draw_open(void)
{
	bg = plat_mem((u32)STRIDE * SH);
	sign = plat_mem(STRIDE * SIGN_H);
	return bg && sign && ready_open();
}
