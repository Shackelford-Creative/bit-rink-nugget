/* SPDX-License-Identifier: GPL-2.0-only */
/* fixed.h: whole-number maths for the rules. No floating point, no machine.
 *
 * fx    a distance in 1/256 rink unit
 * pos   a place on the rink, finer: an fx in its top half. (The top half, so that
 *       reading it is a word read at an even address. A shift by 8 instead, and
 *       gcc reads a word at an odd one, which a 68000 can't.)
 * vel   a speed in 1/4096 rink unit a step (60 steps a second)
 * unit  a direction, 1 = 16384
 */
#ifndef FIXED_H
#define FIXED_H

/* gcc joins two byte writes into a word, at an odd address too, which stops a
 * 68000 dead; Nugget's own kernel is built without this for the same reason.
 * Every file includes this one. */
#ifdef __m68k__
#pragma GCC optimize ("no-store-merging")
#endif

typedef signed char i8;
typedef unsigned char u8;
typedef short i16;
typedef unsigned short u16;
typedef int i32;		/* (32 bits on the 68000 and on a modern computer) */
typedef unsigned int u32;

/* places and directions: x to the right, y down the screen */
typedef struct { i32 x, y; } pos;
typedef struct { i16 x, y; } vec;	/* fx, vel or unit, by use */

/* constants written in rink units (an fx, a pos), rink units a second (a vel), rink units a
 * second each second (a change of vel a step), and seconds (in steps). gcc works them out, so the
 * fractions here never reach the 68000 */
#define FX(u)	((i16)((u) * 256 + ((u) < 0 ? -.5 : .5)))
#define POS(u)	((i32)((u) * 16777216.))
#define VEL(u)	((i16)((u) * 4096 / 60 + .5))
#define ACC(u)	((i16)((u) * 4096 / 3600 + .5))
#define SECS(s)	((i16)((s) * 60 + .5))
#define ONE	16384		/* a unit's 1 */

/* 16 x 16 -> 32: a single muls on the 68000 */
#define MUL(a, b)	((i32)(i16)(a) * (i16)(b))

/* something times a unit, back down by ONE: >> 14, but a 68000 is far quicker at
 * taking a top half than at shifting */
#define BY_ONE(v)	((i16)((i32)((u32)(v) << 2) >> 16))

/* the direction of (x, y) in *n, and its length in the same measure as x, y */
i16 norm(i16 x, i16 y, vec *n);
/* (only the length) */
i16 length(i16 x, i16 y);
/* (x, y) no longer than max */
void limit_(vec *v, i16 max);
/* ... with a quick look first, to skip the call when it's plainly short enough */
#define limit(v, max)	do { if ((i32)ABS((v)->x) + ABS((v)->y) > (max)) limit_(v, max); } while (0)
/* a . n, n a unit */
#define DOT(ax, ay, n)	BY_ONE(MUL(ax, (n).x) + MUL(ay, (n).y))

/* sine and cosine: 256 to a full turn, 1 = ONE */
i16 isin(i16 a);
#define icos(a)	isin((a) + 64)
/* radians (a constant) to that */
#define RAD(r)	((i16)((r) * 40.743665 + ((r) < 0 ? -.5 : .5)))

/* the game's dice: seeded, the same on every machine */
u16 rnd(u32 *s);
/* lo..hi, both included */
i16 rnd_in(u32 *s, i16 lo, i16 hi);

/* worth its room where it's called from: a call costs a 68000 about 100 cycles */
#define FORCE	inline __attribute__((always_inline))
/* not every picture or step: kept out of the function that is, which gets slower around it */
#define APART	__attribute__((noinline))

/* (both take v more than once: nothing in it that changes anything) */
#define CLAMP(v, lo, hi)	((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
#define ABS(v)	((v) < 0 ? -(v) : (v))

#endif
