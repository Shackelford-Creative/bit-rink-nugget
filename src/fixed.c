/* fixed.c: see fixed.h */
#include "fixed.h"
#include "tables.h"

i16 norm(i16 x, i16 y, vec *n)
{
	i16 ax = x, ay = y, big, k;
	i32 l;

	big = ABS(ax);
	if (ABS(ay) > big)
		big = ABS(ay);
	if (!big) {
		n->x = n->y = 0;
		return 0;
	}
	/* scaled so the bigger side is 1024 .. 2047: then the squared length
	 * picks its inverse from a table, with no square root and no division */
	while (big >= 2048)
		big >>= 1, ax >>= 1, ay >>= 1;
	while (big < 1024)
		big <<= 1, ax <<= 1, ay <<= 1;
	k = inv_len[(u16)((u32)(MUL(ax, ax) + MUL(ay, ay)) >> 15)];
	n->x = MUL(ax, k) >> 11;
	n->y = MUL(ay, k) >> 11;
	l = (MUL(x, n->x) + MUL(y, n->y)) >> 14;
	return l > 32767 ? 32767 : l;
}

void limit(vec *v, i16 max)
{
	vec n;
	i16 ax = ABS(v->x), ay = ABS(v->y);

	if ((i32)ax + ay <= max)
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
