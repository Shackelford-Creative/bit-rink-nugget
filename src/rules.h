/* SPDX-License-Identifier: GPL-2.0-only */
/* rules.h: what the rules' two files, engine.c and shootout.c, share */
#ifndef RULES_H
#define RULES_H
#include "engine.h"

#define PX(p)	((i16)((p).x >> 16))	/* a pos's x and y as fx */
#define PY(p)	((i16)((p).y >> 16))

#define BODY	FX(3.5)		/* a skater is a circle this big (radius) */
#define PUCKR	FX(1.5)		/* ... and the puck */
#define CREASE	FX(6)		/* the half circle in front of a net: the other side keeps out */
#define PUCKMAX	VEL(135)	/* as fast as a puck goes */

/* a chance, for rnd() < CH(x) */
#define CH(x)	((u16)((x) * 65535))

/* a step's worth of a speed, as a pos; and moving by it */
#define STEP(v)	((i32)(v) << 16 >> 4)
#define MOVE(p, v)	((p).x += STEP((v).x), (p).y += STEP((v).y))

/* v, going into a wall whose way out is n at speed vn, comes back at bounce (256 = 1) */
void rebound(vec *v, const vec *n, i16 vn, i16 bounce);

/* toward t: speed in proportion to how far (gain in eighths), no faster than
 * top, changing by no more than acc */
static FORCE void steer(const pos *p, vec *v, const vec *t, i16 top, i16 acc, i16 gain)
{
	vec d;

	d.x = t->x - PX(*p);
	d.y = t->y - PY(*p);
	/* (far off it's flat out anyway; this keeps the sum in 16 bits) */
	d.x = CLAMP(d.x, -FX(40), FX(40));
	d.y = CLAMP(d.y, -FX(40), FX(40));
	d.x = MUL(d.x, gain) >> 3;
	d.y = MUL(d.y, gain) >> 3;
	limit(&d, top);
	d.x -= v->x;
	d.y -= v->y;
	limit(&d, acc);
	v->x += d.x;
	v->y += d.y;
}

/* a shootout begins: of its own, or to settle a tied game */
void shootout_start(int tiebreak);
/* ... and its steps, in place of the game's */
void shootout_step(const struct input *in);

#endif
