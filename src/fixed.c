/* SPDX-License-Identifier: GPL-2.0-only */
/* fixed.c: see fixed.h. Directions and lengths come from a table made by mktables.py, so that
 * each costs the 68000 one division and no square root. */
#include "fixed.h"
#include "tables.h"

/* the slope of a line, its short side over its long one: where its direction
 * and length are in the table. The one division there is */
static FORCE const u16 *slope(u16 small, u16 big)
{
#ifdef __m68k__
	u32 q;

	__asm__("moveq #0,%0\n\tmove.w %1,%0\n\tlsl.l #8,%0\n\tdivu.w %2,%0\n\tlsl.w #3,%0"
		: "=&d" (q) : "d" (small), "d" (big) : "cc");
	return (const u16 *)((const u8 *)along + (i16)q);
#else
	return along + ((u32)small << 8) / big * 4;
#endif
}

/* a line's length from its longer side and the table's extra (in 65536ths of that side) */
#define LONGER(big, extra)	((big) + (u16)((u32)(u16)(big) * (extra) >> 16))

/* norm, built into each of the two functions below that use it. The table is for the first eighth of a
 * turn (x the longer side, both positive); the rest is that swapped and turned over */
static FORCE i16 norm_(i16 x, i16 y, vec *n)
{
	u16 ax = ABS(x), ay = ABS(y), l;
	const u16 *a;
	i16 nx, ny;

	if (ax >= ay) {
		if (!ax) {
			n->x = n->y = 0;
			return 0;
		}
		a = slope(ay, ax);
		nx = *a++, ny = *a++;
		l = LONGER(ax, *a);
	} else {
		a = slope(ax, ay);
		ny = *a++, nx = *a++;
		l = LONGER(ay, *a);
	}
	if (x < 0)
		nx = -nx;
	n->x = nx;
	if (y < 0)
		ny = -ny;
	n->y = ny;
	return l > 32767 ? 32767 : l;
}

/* (fixed.h says what this and the rest do) */
i16 norm(i16 x, i16 y, vec *n) { return norm_(x, y, n); }

/* norm without the direction */
i16 length(i16 x, i16 y)
{
	u16 ax = ABS(x), ay = ABS(y), l;

	if (ax < ay)
		l = ax, ax = ay, ay = l;
	if (!ay)
		return ax;
	l = LONGER(ax, slope(ay, ax)[2]);
	return l > 32767 ? 32767 : l;
}

/* (x, y) cut down to max, the same way. The quick check before it is limit's, in fixed.h */
void limit_(vec *v, i16 max)
{
	vec n;

	if (norm_(v->x, v->y, &n) > max) {
		v->x = BY_ONE(MUL(n.x, max));
		v->y = BY_ONE(MUL(n.y, max));
	}
}

/* the table has a quarter of a wave; the rest is that backward and upside down */
i16 isin(i16 a)
{
	a &= 255;
	if (a >= 128)
		return a >= 192 ? -sine[256 - a] : -sine[a - 128];
	return a > 64 ? sine[128 - a] : sine[a];
}

/* xorshift, 13 17 5: 32 bits that go through every number but 0, and the two halves mixed */
u16 rnd(u32 *s)
{
	u32 x = *s;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*s = x;
	return (u16)(x >> 16 ^ x);
}

/* (a multiply and its top half, in place of a remainder: that'd be a division) */
i16 rnd_in(u32 *s, i16 lo, i16 hi)
{
	return (i16)(lo + (i16)((u32)rnd(s) * (u16)(hi - lo + 1) >> 16));
}
