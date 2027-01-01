/* fixed.c: see fixed.h */
#include "fixed.h"
#include "tables.h"

/* a short side over the long one, in 256ths: the one division there is */
static inline u16 slope(u16 small, u16 big)
{
	u32 q = ((u32)small << 8) + (big >> 1);

#ifdef __m68k__
	__asm__("divu.w %1,%0" : "+d" (q) : "d" (big) : "cc");
	return q;
#else
	return q / big;
#endif
}

#define LONGER(big, s)	((big) + (u16)((u32)(u16)(big) * extra[s] >> 16))

i16 norm(i16 x, i16 y, vec *n)
{
	u16 ax = ABS(x), ay = ABS(y), s, l;
	const i16 *a;
	i16 along_x, along_y;

	if (ax >= ay) {
		if (!ax) {
			n->x = n->y = 0;
			return 0;
		}
		s = slope(ay, ax);
		a = along + 2 * s;
		along_x = *a++, along_y = *a;
		l = LONGER(ax, s);
	} else {
		s = slope(ax, ay);
		a = along + 2 * s;
		along_y = *a++, along_x = *a;
		l = LONGER(ay, s);
	}
	n->x = x < 0 ? -along_x : along_x;
	n->y = y < 0 ? -along_y : along_y;
	return l > 32767 ? 32767 : l;
}

i16 length(i16 x, i16 y)
{
	u16 ax = ABS(x), ay = ABS(y), s, l;

	if (ax < ay)
		s = ax, ax = ay, ay = s;
	if (!ay)
		return ax;
	s = slope(ay, ax);
	l = LONGER(ax, s);
	return l > 32767 ? 32767 : l;
}

void limit(vec *v, i16 max)
{
	vec n;
	u16 ax = ABS(v->x), ay = ABS(v->y);

	if (ax + (u32)ay <= (u16)max)
		return;
	if (norm(v->x, v->y, &n) > max) {
		v->x = MUL(n.x, max) >> 14;
		v->y = MUL(n.y, max) >> 14;
	}
}

i16 isin(i16 a)
{
	a &= 255;
	if (a >= 128)
		return a >= 192 ? -sine[256 - a] : -sine[a - 128];
	return a > 64 ? sine[128 - a] : sine[a];
}

u16 rnd(u32 *s)
{
	u32 x = *s;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*s = x;
	return x >> 16 ^ x;
}

i16 rnd_in(u32 *s, i16 lo, i16 hi)
{
	return lo + (i16)((u32)rnd(s) * (u16)(hi - lo + 1) >> 16);
}
