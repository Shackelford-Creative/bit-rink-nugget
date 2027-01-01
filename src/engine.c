/* SPDX-License-Identifier: GPL-2.0-only */
/* engine.c: the rules of play (see engine.h for how to call them, and fixed.h
 * for fx, pos, vel and unit). engine_step, at the end, runs one 60th of a
 * second and is the place to start reading. In order, this file has:
 *
 *   the levels      every number that makes Rookie, Pro and Legend differ
 *   shapes          circles against the boards, nets and posts
 *   who has what    distances and who can play the puck
 *   skating         moving the skaters, and two of them colliding
 *   the puck        shots, passes, sticks, and what breaks
 *   goalies         how they think, stop a shot and hold it
 *   the computer's  one skater on its own, then two or three together
 *   you             the keys: shooting, winding up, poking, passing
 *   the draw        the tug of war at a faceoff
 *   the game        goalies off and on, whistles, periods, goals, and the step
 *
 * A number like 179 with (.7) beside it is that fraction in 256ths: whole
 * numbers and shifts only, because a 68000 has no floating point and divides
 * slowly. Every random choice goes through G.seed, so that the same seed and
 * keys always play the same game, on any machine. */
#include "rules.h"
#include "tables_draw.h"

struct game G;
#ifdef TESTING
vec *engine_test_target;	/* the test player skates to a spot, as touch does */
#endif

/* how far a stick reaches from a skater's middle, and how near the puck's middle
 * has to be for that skater to count as having it */
#define REACH	FX(4.5)
#define PLAYABLE	(REACH + PUCKR + FX(3.5))

/* each level (Difficulty.swift): speeds as vel, distances as fx, times in steps */
struct level {
	i16 top, acc;			/* a CPU skater's top speed, and how fast it changes speed */
	i16 think;			/* how long between decisions */
	i16 aim, bias;			/* how far off its shots are, and how far it leans away from you */
	i16 look;			/* how far ahead it reads the puck (256 = 16 steps) */
	i16 on_lo, on_hi;		/* the draw: getting a stick on the puck */
	i16 pull, vary;			/* how hard it pulls at the draw, give or take (1024 = a pull of 1) */
	i16 surge, lull, every;		/* ... its bursts and lapses, and how long between them */
	u16 surges;			/* the chance that one is a burst */
	u16 shoots;			/* the chance it shoots, each time it thinks of it */
	i16 shot, line;			/* its shot's speed; and it attacks a puck above this line */
	u16 charges, pokes;		/* the chance it goes right at you; and that your poke works on it */
	i16 chase, strike;		/* 256 = 1: how ready it is to go for a loose puck, and how */
					/* squarely behind it, it has to be to drive through it */
	u16 crashes;			/* the chance it follows its shot to the net */
	i16 rebounds;			/* 1024 = 1: how often their goalie gives one up */
	i16 g_track, g_lunge;		/* their goalie's speed following play, and going for a shot */
	i16 g_react, g_error, g_angle;	/* ... how often it looks, how far off it is, and how much it */
					/* comes across to cut the angle (256 = all the way) */
};
/* Rookie, Pro, Legend */
static const struct level levels[3] = {
	{ VEL(44), ACC(200), SECS(.34), FX(7), 0, 48, SECS(.12), SECS(.3),
	  778, 272, 1229, 512, SECS(1.6), CH(.5), CH(.12), VEL(105), FX(50),
	  0, CH(1), 205, 230, CH(.25), 410, 0, 0, 0, 0, 0 },
	{ VEL(60), ACC(305), SECS(.13), FX(2.7), FX(3), 202, SECS(.06), SECS(.2),
	  763, 229, 1843, 614, SECS(1), CH(.6), CH(.4), VEL(105), FX(84),
	  CH(.6), CH(.8), 435, 212, CH(.4), 123, VEL(12), VEL(20), SECS(2.2), FX(42), 64 },
	{ VEL(70), ACC(450), SECS(.13), FX(1.5), FX(3), 202, SECS(.03), SECS(.14),
	  650, 195, 2355, 614, SECS(.7), CH(.7), CH(.7), VEL(118), FX(84),
	  CH(.6), CH(.45), 435, 212, CH(.55), 102, VEL(16), VEL(24), SECS(2), FX(36), 77 },
};
static const struct level *L;		/* the one being played */

/* ... and what 2-on-2 has of its own: the goalies, and your teammate */
struct duo {
	i16 g_track, g_lunge, g_react, g_error, g_angle;	/* their goalie, as in struct level */
	i16 g_out;		/* ... and how far out it comes, in 16ths of a unit */
	/* your teammate: the chance it goes right at whoever has the puck, and how near they must be */
	u16 charges;
	i16 forecheck;
	u16 passes;		/* the chance it passes to you when you're open */
	i16 margin;		/* how much nearer a loose puck than you it must be to go for it */
	u16 shoots;		/* the chance it shoots, each time it thinks of it ... */
	i16 range;		/* ... when nearer their net than this (a y) */
	u16 crashes;		/* the chance it goes to the net when you shoot */
	i16 poke;		/* how near a CPU skater gets before it goes for the puck */
	i16 pull1, pull2;	/* the CPU pulls its goalie with this left, behind by 1 or 2 */
	u16 out_passes;		/* with an extra skater on: passing to an open one, */
	i16 out_error;		/* and how far off */
};
static const struct duo duos[3] = {
	{ VEL(12), VEL(18), SECS(2.2), FX(42), 51, 48, 0, 0, CH(.35), FX(10), CH(.2), FX(36), CH(.35), FX(9),
	  SECS(10), SECS(15), CH(.25), FX(7) },
	{ VEL(18), VEL(36), SECS(.75), FX(11), 154, 56, CH(.3), FX(22), CH(.5), FX(11), CH(.26), FX(40), CH(.4), FX(15),
	  SECS(13), SECS(20), CH(.4), FX(5) },
	{ VEL(24), VEL(42), SECS(.75), FX(10), 166, 56, CH(.45), FX(30), CH(.5), FX(9), CH(.34), FX(44), CH(.5), FX(19),
	  SECS(20), SECS(28), CH(.55), FX(4) },
};
static const struct duo *D;		/* the one being played */
/* your teammate reads the play as Pro's skaters do, or on Legend as Legend's */
static const struct level *mate_level;
#define MATE	1		/* (when there are four) */
#define DUO	(G.side > 1)	/* this is 2-on-2 */
#define SIDE(i)	(G.sk[i].side)	/* whose skater i is */

/* ---- shapes ---- */

/* how far outside the boards' inner edge (negative: on the ice) */
i16 board_distance(i16 x, i16 y)
{
	i16 qx = ABS(x - FX(R_CX)) - FX((R_RIGHT - R_LEFT) / 2 - R_CORNER);
	i16 qy = ABS(y - FX(R_CY)) - FX((R_BOTTOM - R_TOP) / 2 - R_CORNER);

	if (qx > 0 && qy > 0)
		return length(qx, qy) - FX(R_CORNER);
	return (qx > qy ? qx : qy) - FX(R_CORNER);
}

/* (see rules.h. 256 parts of vn stop it at the wall, and bounce more send it back) */
void rebound(vec *v, const vec *n, i16 vn, i16 bounce)
{
	i32 k = ((i32)vn * (256 + bounce)) >> 8;

	v->x -= (k * n->x) >> 14;
	v->y -= (k * n->y) >> 14;
}

/* keeps a circle inside the boards; how hard it hit them (vel) */
i16 hit_boards(pos *p, vec *v, i16 r, i16 bounce)
{
	i16 x = PX(*p), y = PY(*p), hit = 0;
	const i16 xl = FX(R_LEFT + R_CORNER), xr = FX(R_RIGHT - R_CORNER);
	const i16 yt = FX(R_TOP + R_CORNER), yb = FX(R_BOTTOM - R_CORNER);

	if ((x < xl || x > xr) && (y < yt || y > yb)) {
		i16 cx = x < xl ? xl : xr, cy = y < yt ? yt : yb, m = FX(R_CORNER) - r, vn;
		vec n;

		if (norm(x - cx, y - cy, &n) <= m)
			return 0;
		p->x = ((i32)cx << 16) + (MUL(n.x, m) << 2);
		p->y = ((i32)cy << 16) + (MUL(n.y, m) << 2);
		vn = DOT(v->x, v->y, n);
		if (vn > 0) {
			rebound(v, &n, vn, bounce);
			hit = vn;
		}
		return hit;
	}
	if (x < FX(R_LEFT) + r) {
		p->x = (i32)(FX(R_LEFT) + r) << 16;
		if (v->x < 0)
			hit = -v->x, v->x = MUL(hit, bounce) >> 8;
	} else if (x > FX(R_RIGHT) - r) {
		p->x = (i32)(FX(R_RIGHT) - r) << 16;
		if (v->x > 0)
			hit = v->x, v->x = -(MUL(hit, bounce) >> 8);
	}
	if (y < FX(R_TOP) + r) {
		p->y = (i32)(FX(R_TOP) + r) << 16;
		if (v->y < 0) {
			if (-v->y > hit)
				hit = -v->y;
			v->y = MUL(-v->y, bounce) >> 8;
		}
	} else if (y > FX(R_BOTTOM) - r) {
		p->y = (i32)(FX(R_BOTTOM) - r) << 16;
		if (v->y > 0) {
			if (v->y > hit)
				hit = v->y;
			v->y = -(MUL(v->y, bounce) >> 8);
		}
	}
	return hit;
}

/* a circle against a net's box; with open, a puck can go in the front */
i16 hit_net(int top, pos *p, vec *v, i16 r, int open, i16 bounce)
{
	i16 x = PX(*p), y = PY(*p), qx, qy, vn, d;
	const i16 x0 = FX(NET_L), x1 = FX(NET_R);
	i16 y0 = top ? FX(LINE_TOP - NET_DEPTH) : FX(LINE_BOT);
	i16 y1 = y0 + FX(NET_DEPTH);
	vec n;

	if (x <= x0 - r || x >= x1 + r || y <= y0 - r || y >= y1 + r)
		return 0;
	if (open && ABS(x - FX(R_CX)) < FX(6) && (top ? y >= y0 : y <= y1))
		return 0;
	qx = CLAMP(x, x0, x1);
	qy = CLAMP(y, y0, y1);
	if (qx == x && qy == y) {
		/* inside: out by the nearest side */
		i16 a = x - x0, b = x1 - x, c = y - y0, e = y1 - y;

		n.x = n.y = 0;
		if (a <= b && a <= c && a <= e)
			n.x = -ONE, p->x = (i32)(x0 - r) << 16;
		else if (b <= c && b <= e)
			n.x = ONE, p->x = (i32)(x1 + r) << 16;
		else if (c <= e)
			n.y = -ONE, p->y = (i32)(y0 - r) << 16;
		else
			n.y = ONE, p->y = (i32)(y1 + r) << 16;
	} else {
		d = norm(x - qx, y - qy, &n);
		if (d >= r)
			return 0;
		p->x = ((i32)qx << 16) + (MUL(n.x, r) << 2);
		p->y = ((i32)qy << 16) + (MUL(n.y, r) << 2);
	}
	vn = DOT(v->x, v->y, n);
	if (vn >= 0)
		return 0;
	rebound(v, &n, vn, bounce);
	return -vn;
}

/* a circle off both of a goal's posts */
i16 hit_posts(int top, pos *p, vec *v, i16 r)
{
	i16 line = top ? FX(LINE_TOP) : FX(LINE_BOT), m = r + FX(.7), hit = 0, k;

	for (k = 0; k < 2; k++) {
		i16 px = k ? FX(NET_R - .5) : FX(NET_L + .5), dx = PX(*p) - px, dy = PY(*p) - line, d, vn;
		vec n;

		if (ABS(dx) >= m || ABS(dy) >= m)
			continue;
		d = norm(dx, dy, &n);
		if (d >= m || !d)
			continue;
		p->x = ((i32)px << 16) + (MUL(n.x, m) << 2);
		p->y = ((i32)line << 16) + (MUL(n.y, m) << 2);
		vn = DOT(v->x, v->y, n);
		if (vn < 0) {
			rebound(v, &n, vn, 218);	/* (.85) */
			if (-vn > hit)
				hit = -vn;
		}
	}
	return hit;
}

/* ---- who has what ---- */

/* how far apart two places are, fx */
static i16 dist(i16 ax, i16 ay, i16 bx, i16 by)
{
	return length(ax - bx, ay - by);
}

/* how far each skater is from the puck: worked out once while the computer's
 * skaters think, since nobody moves then (known: a bit each, and a bit for that) */
static i16 apart[NSKATERS];
static u8 known;
#define THINKING	128		/* (the bit that says it's on) */

/* how far skater i is from the puck, from apart[] when that can be used */
static i16 puck_dist(int i)
{
	i16 d;

	if (known & 1 << i)
		return apart[i];
	d = dist(PX(G.pk), PY(G.pk), PX(G.sk[i].p), PY(G.sk[i].p));
	if (known)
		known |= 1 << i, apart[i] = d;
	return d;
}

/* skater i can play the puck: it's near, loose, and the skater has a stick */
int has_puck(int i)
{
	i16 dx = PX(G.pk) - PX(G.sk[i].p), dy = PY(G.pk) - PY(G.sk[i].p);

	if (G.held_by >= 0 || ABS(dx) >= PLAYABLE || ABS(dy) >= PLAYABLE || G.m[i].bare)
		return 0;
	return puck_dist(i) < PLAYABLE;
}

/* not just poked off the puck */
static int can_play(int i) { return !G.m[i].fumble; }

/* a side's skaters, one after another. (Your extra one comes after the CPU's) */
#define FIRST(side)	((side) == YOU ? 0 : G.cpu)
#define EACH(i, side)	for (i = FIRST(side); i >= 0; i = G.next[i])
/* a side has its extra one on */
#define MORE(side)	(G.extra >= 0 && SIDE((int)G.extra) == (side))

/* that side's goalie is out of the net */
static int net_empty(int side) { return G.goalies && G.net[side] != IN_NET; }

/* the skater of a side with the puck, or -1 */
static int carrier(int side)
{
	int i;

	EACH(i, side)
		if (has_puck(i))
			return i;
	return -1;
}

/* how far a side's nearest skater is from (x, y) */
static i16 room(int side, i16 x, i16 y)
{
	i16 d, least = 32767;
	int i;

	EACH(i, side) {
		d = dist(x, y, PX(G.sk[i].p), PY(G.sk[i].p));
		if (d < least)
			least = d;
	}
	return least;
}

/* the line a side shoots at, and which way is into that net */
#define LINE(side)	((side) == YOU ? FX(LINE_TOP) : FX(LINE_BOT))
#define INTO(side)	((side) == YOU ? -1 : 1)

/* a target kept on the ice and out of the other side's crease. (Asked for in
 * 32 bits: from a corner, a spot past the boards can be too far for 16) */
static void aim_at(int i, i32 to_x, i32 to_y)
{
	struct skater *s = &G.sk[i];
	i16 line = LINE(s->side), m = CREASE + FX(1.5);
	i16 x = CLAMP(to_x, FX(R_LEFT) + BODY, FX(R_RIGHT) - BODY);
	i16 y = CLAMP(to_y, FX(R_TOP) + BODY, FX(R_BOTTOM) - BODY);
	vec n;

	if ((s->side == YOU ? y > line : y < line) && ABS(y - line) < m && ABS(x - FX(R_CX)) < m &&
	    norm(x - FX(R_CX), y - line, &n) < m) {
		if (!n.x && !n.y)
			n.y = s->side == YOU ? ONE : -ONE;
		x = FX(R_CX) + (BY_ONE(MUL(n.x, m)));
		y = line + (BY_ONE(MUL(n.y, m)));
	}
	s->t.x = x;
	s->t.y = y;
}

/* ---- skating ---- */

/* out on the open ice, clear of the boards, the nets and the creases */
#define OPEN_ICE(p, r)	(PX(p) >= FX(R_LEFT) + (r) && PX(p) <= FX(R_RIGHT) - (r) && \
			 PY(p) >= FX(LINE_TOP + 8) && PY(p) <= FX(LINE_BOT - 8))

/* In 2-on-2 the skaters and goalies go two steps at a time, every other step:
 * 30 times a second is as often as the screen shows them, and it halves the
 * work. The puck, which is much faster, always goes one at a time. */
#define TWICE	DUO

/* a skater's step: along its speed, then out of whatever it has skated into */
static FORCE void move_skater(struct skater *s)
{
	i16 line = LINE(s->side), m = CREASE + FX(1.5), dx, dy, vn;
	vec n;

	MOVE(s->p, s->v);
	if (TWICE)
		MOVE(s->p, s->v);
	if (OPEN_ICE(s->p, BODY))
		return;
	hit_boards(&s->p, &s->v, BODY, 38);	/* (.15) */
	if (PY(s->p) < FX(LINE_TOP) + BODY)
		hit_net(1, &s->p, &s->v, BODY, 0, 26);
	else if (PY(s->p) > FX(LINE_BOT) - BODY)
		hit_net(0, &s->p, &s->v, BODY, 0, 26);
	if (TWICE)	/* (a longer stride can be squeezed farther out again) */
		hit_boards(&s->p, &s->v, BODY, 38);
	/* out of the other side's crease */
	dx = PX(s->p) - FX(R_CX);
	dy = PY(s->p) - line;
	if ((s->side == YOU ? dy > 0 : dy < 0) && ABS(dx) < m && ABS(dy) < m && norm(dx, dy, &n) < m) {
		s->p.x = POS(R_CX) + (MUL(n.x, m) << 2);
		s->p.y = ((i32)line << 16) + (MUL(n.y, m) << 2);
		vn = DOT(s->v.x, s->v.y, n);
		if (vn < 0)
			rebound(&s->v, &n, vn, 0);
	}
}

/* two skaters who overlap: both are moved apart and bounced off each other. Hard enough, between the
 * two sides, and it counts as a body check */
static void collide(struct skater *a, struct skater *b)
{
	i16 dx = PX(b->p) - PX(a->p), dy = PY(b->p) - PY(a->p), d, rel;
	i32 o;
	vec n;

	if (ABS(dx) >= 2 * BODY || ABS(dy) >= 2 * BODY)
		return;
	d = norm(dx, dy, &n);
	if (d >= 2 * BODY)
		return;
	if (!d)
		n.y = -ONE;
	o = (2 * BODY - d) >> 1;
	a->p.x -= (o * n.x) << 2;
	a->p.y -= (o * n.y) << 2;
	b->p.x += (o * n.x) << 2;
	b->p.y += (o * n.y) << 2;
	rel = DOT(b->v.x - a->v.x, b->v.y - a->v.y, n);
	if (rel < 0) {
		i32 k = (-(i32)rel * 3) >> 2;

		a->v.x -= (k * n.x) >> 14;
		a->v.y -= (k * n.y) >> 14;
		b->v.x += (k * n.x) >> 14;
		b->v.y += (k * n.y) >> 14;
		if (a->side != b->side && -rel > VEL(35) && !G.check_gap) {
			G.events |= EV_CHECK;
			G.check_gap = SECS(.3);
		}
	}
	/* (neither one pushed through the boards) */
	hit_boards(&a->p, &a->v, BODY, 38);
	hit_boards(&b->p, &b->v, BODY, 38);
}

/* ---- the puck ---- */

/* the puck moved straight to (x, y): 1 if a post or a net is in the way, with
 * where it stops in *x, *y */
static int path_blocked(i16 *x, i16 *y)
{
	i16 px = PX(G.pk), py = PY(G.pk), dx = *x - px, dy = *y - py, n, k, atx = px, aty = py, top;
	i16 lo = py < *y ? py : *y, hi = py < *y ? *y : py;
	i16 ax = ABS(px - FX(R_CX)), bx = ABS(*x - FX(R_CX));

	/* (most of the ice is nowhere near a net) */
	if ((hi < FX(LINE_BOT - 2) && lo > FX(LINE_TOP + 2)) || (ax < bx ? ax : bx) > FX(14))
		return 0;
	top = py < FX(R_CY);
	n = (ABS(dx) > ABS(dy) ? ABS(dx) : ABS(dy)) / FX(.5) + 1;
	for (k = 1; k <= n; k++) {
		i16 qx = px + (i16)((i32)dx * k / n), qy = py + (i16)((i32)dy * k / n);
		pos p;
		vec v;

		p.x = (i32)qx << 16;
		p.y = (i32)qy << 16;
		v.x = v.y = 0;
		hit_posts(top, &p, &v, PUCKR);
		hit_net(top, &p, &v, PUCKR, 1, 0);
		if (MUL(PX(p) - qx, dx) + MUL(PY(p) - qy, dy) < 0) {
			*x = atx;
			*y = aty;
			return 1;
		}
		atx = qx;
		aty = qy;
	}
	return 0;
}

/* the puck to the front of skater i's stick, facing n, unless something's in the way */
static void puck_to_front(int i, const vec *n)
{
	i16 x = PX(G.sk[i].p) + (BY_ONE(MUL(n->x, REACH + PUCKR)));
	i16 y = PY(G.sk[i].p) + (BY_ONE(MUL(n->y, REACH + PUCKR)));

	if (board_distance(x, y) < -PUCKR && !path_blocked(&x, &y)) {
		if (known)
			known = THINKING;	/* (the distances are all new) */
		G.pk.x = (i32)x << 16;
		G.pk.y = (i32)y << 16;
	}
}

/* skater i could put it on net from here */
int sees_net(int i)
{
	struct skater *s = &G.sk[i];
	i16 line = LINE(s->side), x, y;
	vec n;

	if (s->side == YOU ? PY(G.pk) <= line : PY(G.pk) >= line)
		return 0;
	norm(FX(R_CX) - PX(s->p), line + INTO(s->side) * FX(2) - PY(s->p), &n);
	x = PX(s->p) + (BY_ONE(MUL(n.x, REACH + PUCKR)));
	y = PY(s->p) + (BY_ONE(MUL(n.y, REACH + PUCKR)));
	return !path_blocked(&x, &y);
}

/* (a fresh spot in the goal mouth, leaning away from you) */
static void new_aim(int i)
{
	const struct level *B = SIDE(i) == YOU ? mate_level : L;
	i16 away = PX(G.sk[0].p) > FX(R_CX) ? -B->bias : B->bias;

	away += rnd_in(&G.seed, -B->aim, B->aim);
	G.m[i].aim = CLAMP(away, -FX(8), FX(8));
}

/* skater i has the puck in hand: the other side's latest pass doesn't count now */
static void played(int i)
{
	const int side = SIDE(i);

	G.touch = G.control = side;
	G.latest[side] = i;
	G.feed[side ^ 1] = -1;
}

/* its stick breaks on the shot: the puck dribbles off, somewhere toward the net */
static APART void snap(int i)
{
	struct skater *s = &G.sk[i];
	const i16 a = rnd_in(&G.seed, RAD(-.6), RAD(.6)), speed = rnd_in(&G.seed, VEL(14), VEL(28));
	vec n;

	G.m[i].bare = rnd_in(&G.seed, SECS(3.5), SECS(5));
	G.bits.x = s->p.x + (s->side == YOU ? POS(3) : -POS(3));
	G.bits.y = s->p.y + (s->side == YOU ? -POS(3) : POS(3));
	G.bits_left = SECS(3);
	norm(FX(R_CX) - PX(G.pk), LINE(s->side) - PY(G.pk), &n);
	G.pv.x = (MUL(s->v.x, 102) >> 8) + (i16)(MUL((MUL(n.x, icos(a)) - MUL(n.y, isin(a))) >> 14, speed) >> 14);
	G.pv.y = (MUL(s->v.y, 102) >> 8) + (i16)(MUL((MUL(n.x, isin(a)) + MUL(n.y, icos(a))) >> 14, speed) >> 14);
	played(i);
	if (G.timer_by == i)
		G.timer_by = -1;
	G.events |= EV_SNAP;
}

/* new ones for everyone, at a goal or a whistle */
static void new_sticks(void)
{
	int i;

	if (G.m[0].bare)
		G.events |= EV_STICK;
	for (i = 0; i < G.n; i++)
		G.m[i].bare = 0;
}

/* a shot by skater i: aimed is -1 left, 1 right, 0 for the side away from the
 * other skater, or the middle of an empty net */
static void shoot(int i, i16 speed, i16 error, int aimed)
{
	struct skater *s = &G.sk[i];
	i16 line = LINE(s->side), range, spread, x, high, least = 32767, ox = 0;
	int j;
	vec n;
	const int empty = net_empty(s->side ^ 1) && !aimed;

	/* (once every few games) */
	if (speed >= VEL(100) && rnd(&G.seed) < (DUO ? CH(.006) : CH(.012))) {
		snap(i);
		return;
	}

	/* (the other skater: the one nearest the net) */
	if (!aimed && !empty) {
		EACH(j, s->side ^ 1) {
			range = dist(PX(G.sk[j].p), PY(G.sk[j].p), FX(R_CX), line);
			if (range < least)
				least = range, ox = PX(G.sk[j].p);
		}
		aimed = ox > FX(R_CX) ? -1 : 1;
	}
	range = dist(PX(s->p), PY(s->p), FX(R_CX), line);
	/* farther out, or with a skater on you, it's less accurate */
	spread = error;
	if (range > FX(12))
		spread += MUL(range - FX(12), 41) >> 8;
	if (room(s->side ^ 1, PX(s->p), PY(s->p)) < FX(9))
		spread += FX(2.5);
	if (empty)		/* (a long one, in a hurry) */
		spread += spread >> 1;
	x = FX(R_CX) + aimed * FX(3.3) + rnd_in(&G.seed, -spread, spread);
	line += INTO(s->side) * FX(2);
	norm(x - PX(s->p), line - PY(s->p), &n);
	puck_to_front(i, &n);
	norm(x - PX(G.pk), line - PY(G.pk), &n);
	G.pv.x = BY_ONE(MUL(n.x, speed));
	G.pv.y = BY_ONE(MUL(n.y, speed));
	played(i);
	/* harder shots ride up more often: (speed - 60) / 100, .15 to .65 */
	high = (speed - VEL(60)) / (VEL(100) / 64);
	high = CLAMP(high, 10, 42);
	G.shot_high = (rnd(&G.seed) & 63) < high;
	if (G.shot_high)
		G.lift = SECS(.6);
	G.shot_by = s->side;
	G.shot_from.x = PX(s->p);
	G.shot_from.y = PY(s->p);
	G.shot_age = 0;
	G.pass_to = -1;
	/* a teammate may go to the net (in 1-on-1 the CPU may follow its own shot in) */
	EACH(j, s->side)
		if (j && (j != i || !DUO) && rnd(&G.seed) < (j == MATE && DUO ? D->crashes : L->crashes))
			G.m[j].crash = SECS(1.4);
	G.events |= EV_SHOT;
}

/* the puck from skater i to where skater j is heading, firm enough to get
 * there, and up to error off */
static void kick(int i, int j, i16 error)
{
	struct skater *s = &G.sk[i], *to = &G.sk[j];
	i16 far = dist(PX(to->p), PY(to->p), PX(G.pk), PY(G.pk)), speed, t, x, y;
	vec n;

	speed = VEL(55) + (i16)(MUL(far, 75) >> 8);	/* (1.1 a unit) */
	speed = CLAMP(speed, VEL(70), VEL(115));
	t = ((i32)far << 4) / speed;			/* (steps) */
	if (t > 30)
		t = 30;
	x = PX(to->p) + (i16)(MUL(to->v.x, t) >> 4);
	y = PY(to->p) + (i16)(MUL(to->v.y, t) >> 4);
	if (error)
		x += rnd_in(&G.seed, -error, error);
	x = CLAMP(x, FX(R_LEFT + 4), FX(R_RIGHT - 4));
	y = CLAMP(y, FX(R_TOP + 4), FX(R_BOTTOM - 4));
	norm(x - PX(s->p), y - PY(s->p), &n);
	puck_to_front(i, &n);
	norm(x - PX(G.pk), y - PY(G.pk), &n);
	G.pv.x = BY_ONE(MUL(n.x, speed));
	G.pv.y = BY_ONE(MUL(n.y, speed));
	played(i);
	if (G.shot_by >= 0 && G.shot_by != s->side)
		G.shot_by = -1;
	G.feed[s->side] = i;
	G.pass_to = j;
	G.pass_left = 120;
	G.pass_feed = 1;
	G.events |= EV_PASS;
}

/* a pass is on its way to your side */
static int your_pass(void) { return G.pass_to >= 0 && SIDE((int)G.pass_to) == YOU; }

/* the puck against skater i's stick, or body without one: pushed out of it, and then taken (a pass to
 * them), or knocked off it. This is where control changes hands */
static void hit_puck(int i)
{
	struct skater *s = &G.sk[i];
	i16 dx = PX(G.pk) - PX(s->p), dy = PY(G.pk) - PY(s->p), d, rel, x, y;
	i16 m = REACH + PUCKR;
	int bare;
	vec n;

	if (ABS(dx) >= m || ABS(dy) >= m || !can_play(i))
		return;
	d = norm(dx, dy, &n);
	/* (without a stick only the body stops it, and it can't be controlled) */
	if ((bare = G.m[i].bare))
		m = BODY + PUCKR;
	if (d >= m)
		return;
	if (!d)
		n.y = s->side == YOU ? -ONE : ONE;
	x = PX(s->p) + (BY_ONE(MUL(n.x, m)));
	y = PY(s->p) + (BY_ONE(MUL(n.y, m)));
	path_blocked(&x, &y);
	G.pk.x = (i32)x << 16;
	G.pk.y = (i32)y << 16;
	rel = DOT(G.pv.x - s->v.x, G.pv.y - s->v.y, n);
	if (rel >= 0)
		return;
	if (bare) {
		rebound(&G.pv, &n, rel, 102);		/* (.4) */
		G.pv.x += MUL(s->v.x, 77) >> 8;
		G.pv.y += MUL(s->v.y, 77) >> 8;
		G.touch = s->side, G.latest[s->side] = i;
		return;
	}
	if (G.pass_to == i) {
		/* soft hands: taken, not knocked away */
		G.pv.x = s->v.x + (BY_ONE(MUL(n.x, VEL(4))));
		G.pv.y = s->v.y + (BY_ONE(MUL(n.y, VEL(4))));
		G.pass_to = -1;
		if (G.pass_feed)
			G.timer_by = i, G.timer_left = 60;
		if (!i)
			G.call = 0;
	} else {
		rebound(&G.pv, &n, rel, 179);		/* (.7) */
		G.pv.x += MUL(s->v.x, 77) >> 8;		/* (.3) */
		G.pv.y += MUL(s->v.y, 77) >> 8;
		if (rel < -VEL(60))
			G.lift = SECS(.6);		/* (it pops up) */
	}
	rel = -rel;
	if (rel > VEL(20) && !G.hit_gap) {
		G.events |= EV_HIT;
		G.hit_gap = SECS(.12);
	}
	G.touch = s->side, G.latest[s->side] = i;
	/* a soft touch takes control; a hard shot glancing off stays the shooter's */
	if (rel < VEL(40))
		played(i);
	if (s->side == CPU) {
		if (your_pass())
			G.pass_to = -1;
		if (G.timer_by >= 0 && SIDE((int)G.timer_by) == YOU)
			G.timer_by = -1;
		new_aim(i);
	}
}

/* ---- goalies ---- */

#define PAD	(FX(1.6) + FX(1.3))	/* a pad and the puck */

/* goalie k in the middle of its net, standing still */
static void goalie_home(int k)
{
	struct goalie *g = &G.go[k];

	g->p.x = POS(R_CX);
	g->p.y = k == CPU ? POS(LINE_TOP + 3) : POS(LINE_BOT - 3);
	g->v.x = g->v.y = 0;
	g->t.x = PX(g->p);
	g->t.y = PY(g->p);
	g->top = VEL(20);
	g->timer = 0;
}

/* a shot stopped: held, kicked out, or controlled */
static void stop_shot(int k, const vec *n, i16 rel)
{
	struct goalie *g = &G.go[k];
	i16 speed = -rel, out = k == CPU ? 1 : -1, side = G.pk.x >= g->p.x ? 1 : -1;
	i16 line = k == CPU ? FX(LINE_TOP) : FX(LINE_BOT), reach = PX(G.pk) - PX(g->p), range;
	int desperate = 0, glove;
	i32 chance;

	/* beaten, lunging across, and it's going in: a desperation save */
	if (ABS(reach) > FX(3) && g->v.x * side > VEL(12)) {
		i32 x = PX(G.pk);

		if (ABS(G.pv.y) > 64 && (G.pv.y > 0) == (line > PY(G.pk)))
			x += (i32)G.pv.x * (line - PY(G.pk)) / G.pv.y;
		desperate = ABS(x - FX(R_CX)) < FX(4.5);
	}
	glove = !desperate && G.shot_by >= 0 && G.shot_high && side == out;
	range = G.shot_by >= 0 ? dist(G.shot_from.x, G.shot_from.y, FX(R_CX), line) >> 8 : 30;
	/* more rebounds off hard shots and from close in */
	chance = k == CPU ? L->rebounds : 133;
	chance = chance * CLAMP(speed, VEL(40), VEL(130)) / VEL(100);
	range = CLAMP(384 - (range - 10) * 6, 154, 384);
	chance = chance * range >> 8;
	if (desperate)
		chance = chance * 5 >> 1;
	if (glove) {
		G.pv.x = G.pv.y = 0;
		G.held_by = k;
		G.held_left = SECS(.55);
	} else if ((rnd(&G.seed) & 1023) < chance) {
		i16 a = side * rnd_in(&G.seed, RAD(-.35), RAD(1.05));
		i16 kick = (i32)speed * rnd_in(&G.seed, 77, 115) >> 8;

		kick = CLAMP(kick, VEL(26), VEL(48));
		G.pk.y = g->p.y + out * ((i32)(PAD + FX(.2)) << 16);
		G.pv.x = BY_ONE(MUL(isin(a), kick));
		G.pv.y = out * (BY_ONE(MUL(icos(a), kick)));
		G.rebound_age = 0;
		G.rebound_off = k;
		G.events |= EV_REBOUND;
	} else
		rebound(&G.pv, n, rel, 141);		/* (.55) */
	if (!(G.events & EV_REBOUND))
		for (range = 0; range < G.n; range++)
			G.m[range].crash = 0;
	G.saves[k]++;
	G.shots[k ^ 1]++;
	if (!G.save_gap)
		G.events |= EV_SAVE;
	G.save_gap = SECS(.6);
	G.shot_by = -1;
}

/* the puck against goalie k, who is three circles side by side: two pads and what is between. A shot
 * is stopped by stop_shot; anything softer just bounces off */
static void goalie_block(int k)
{
	static const i16 pads[3] = { FX(-2.7), 0, FX(2.7) };
	struct goalie *g = &G.go[k];
	i16 dy = PY(G.pk) - PY(g->p), dx0 = PX(G.pk) - PX(g->p), out = k == CPU ? 1 : -1, j;

	if (ABS(dy) >= PAD || ABS(dx0) >= PAD + FX(2.7))
		return;
	for (j = 0; j < 3; j++) {
		i16 dx = PX(G.pk) - PX(g->p) - pads[j], d, rel;
		vec n;

		dy = PY(G.pk) - PY(g->p);
		if (ABS(dx) >= PAD || ABS(dy) >= PAD)
			continue;
		d = norm(dx, dy, &n);
		if (d >= PAD)
			continue;
		/* always out of the net, never in behind the goalie */
		if (n.y * out < 4915) {			/* (.3) */
			vec q = n;

			norm(q.x, 4915 * out, &n);
			if (!q.x)
				n.x = 0, n.y = ONE * out;
		}
		G.pk.x = g->p.x + ((i32)pads[j] << 16) + (MUL(n.x, PAD) << 2);
		G.pk.y = g->p.y + (MUL(n.y, PAD) << 2);
		if (G.charge)
			G.blocked = 1;
		rel = DOT(G.pv.x - g->v.x, G.pv.y - g->v.y, n);
		if (rel < 0) {
			int shot = G.shot_by >= 0 && G.shot_by != k && G.shot_age < 60;
			int theirs = shot || G.control != k;

			G.pass_to = -1;
			if (theirs && (-rel > VEL(60) || (-rel > VEL(30) && shot))) {
				stop_shot(k, &n, rel);
				return;
			}
			rebound(&G.pv, &n, rel, 141);
			if (theirs && -rel > VEL(30) && !G.save_gap) {
				G.events |= EV_SAVE;
				G.save_gap = SECS(.6);
			}
		}
	}
}

/* out of the glove: down beside the net, off toward the corner with more room */
static void release_held(void)
{
	int k = G.held_by;
	struct goalie *g = &G.go[k];
	i16 out = k == CPU ? 1 : -1, side, a;

	side = room(k ^ 1, PX(g->p) + FX(5), PY(g->p)) > room(k ^ 1, PX(g->p) - FX(5), PY(g->p)) ? 1 : -1;
	G.held_by = -1;
	G.pk.x = g->p.x + side * POS(5);
	G.pk.y = g->p.y + out * POS(1.5);
	a = rnd_in(&G.seed, RAD(1.3), RAD(1.5));
	G.pv.x = side * (BY_ONE(MUL(isin(a), VEL(48))));
	G.pv.y = out * (BY_ONE(MUL(icos(a), VEL(48))));
}

/* the puck's near a skater of the other side, in close and not just shot */
static int carried_in(int k, i16 line)
{
	i16 d = dist(PX(G.pk), PY(G.pk), FX(R_CX), line);

	if (G.held_by >= 0 || (k == CPU ? PY(G.pk) <= line : PY(G.pk) >= line))
		return 0;
	if (d >= (G.cradled && k == CPU ? FX(18) : FX(7)))
		return 0;
	if (G.shot_by == (k ^ 1) && G.shot_age < 60)
		return 0;
	return room(k ^ 1, PX(G.pk), PY(G.pk)) < REACH + PUCKR + FX(12);
}

/* goalie k's step. Every so often (its reaction time) it picks a place to stand, a bit wrong on
 * purpose; in between it just moves there. It squares up to a puck carried in, goes across for a shot,
 * hugs the post for a puck down low, and otherwise comes out to cut the angle */
static void think_goalie(int k)
{
	struct goalie *g = &G.go[k];
	i16 line = k == CPU ? FX(LINE_TOP) : FX(LINE_BOT), out = k == CPU ? 1 : -1;
	i16 track, lunge, react, error, angle, far = 48, lo, hi, y;
	i32 x;			/* (where a shot will cross can be a long way off) */
	int in;

	in = carried_in(k, line);
	g->timer -= TWICE ? 2 : 1;
	if (in && g->timer > SECS(.05))
		g->timer = 0;
	if (g->timer <= 0) {
		i16 coming = -G.pv.y * out;

		if (k == CPU) {
			track = L->g_track, lunge = L->g_lunge, react = L->g_react;
			error = L->g_error, angle = L->g_angle;
			if (DUO) {
				track = D->g_track, lunge = D->g_lunge, react = D->g_react;
				error = D->g_error, angle = D->g_angle, far = D->g_out;
			}
			/* (a game that's got away from you, below Legend) */
			if (G.level != LEGEND && G.goals[CPU] >= G.goals[YOU] + 3) {
				react += (react >> 2) + (react >> 4);
				error += FX(2);
			}
		} else if (DUO) {
			track = VEL(20), lunge = VEL(36), react = SECS(.58), error = FX(9), angle = 256, far = 56;
		} else {
			track = VEL(10), lunge = VEL(22), react = SECS(.6), error = FX(9), angle = 102;
		}
		/* (the other side's extra skater, parked in front: it can't see as well) */
		if (DUO && G.extra >= 0 && SIDE((int)G.extra) != k &&
		    dist(PX(G.sk[(int)G.extra].p), PY(G.sk[(int)G.extra].p), FX(R_CX), line) < FX(12)) {
			react += react >> 2;
			error += FX(3.5);
		}
		g->timer = react;
		x = PX(G.pk);
		y = line + out * (far << 4);
		if (in) {
			/* square up to a puck carried in close */
			if (coming > VEL(40) && (PY(G.pk) - PY(g->p)) * out > 0)
				x += (i32)G.pv.x * (PY(g->p) - PY(G.pk)) / G.pv.y;
			g->top = lunge * 2;
			g->timer = SECS(.05);
		} else if (coming > VEL(40) && (PY(G.pk) - line) * out > 0) {
			y = PY(g->p);
			if ((PY(G.pk) - y) * out > 0)
				x += (i32)G.pv.x * (y - PY(G.pk)) / G.pv.y;
			g->top = lunge;
		} else if ((PY(G.pk) - line) * out < FX(7)) {
			/* down low or behind the net: back on the line, at the near post */
			y = line + out * FX(.9);
			g->top = MUL(track, 358) >> 8;
		} else {
			i16 depth = ABS(PY(G.pk) - line) >> 4;

			x = FX(R_CX) + (i16)((MUL(PX(G.pk) - FX(R_CX), far) / depth * angle) >> 8);
			g->top = track;
		}
		if (!in)
			x += rnd_in(&G.seed, -error, error);
		g->t.x = CLAMP(x, FX(R_CX - 4), FX(R_CX + 4));
		lo = k == CPU ? line + FX(.9) : line - FX(6);
		hi = k == CPU ? line + FX(6) : line - FX(.9);
		g->t.y = CLAMP(y, lo, hi);
	}
	/* (always between two places inside its crease, so it stays there) */
	steer(&g->p, &g->v, &g->t, g->top, TWICE ? ACC(1200) : ACC(600), 21);
	MOVE(g->p, g->v);
	if (TWICE)
		MOVE(g->p, g->v);
	g->p.x = CLAMP(g->p.x, POS(R_CX - 4), POS(R_CX + 4));
}

/* ---- the computer's skater ---- */

/* going to the net for a rebound, until the other side has it */
static int crashing(int i)
{
	if (G.m[i].crash && carrier(SIDE(i) ^ 1) >= 0)
		G.m[i].crash = 0;
	return G.m[i].crash;
}

/* skater i to the net: after the rebound if there is one, or to wait in front for it */
static void go_crash(int i)
{
	struct skater *me = &G.sk[i];

	if (G.rebound_age < SECS(1.5) && G.rebound_off != me->side && puck_dist(i) < FX(22))
		aim_at(i, PX(G.pk) + (MUL(G.pv.x, 96) >> 8), PY(G.pk) + (MUL(G.pv.y, 96) >> 8));
	else
		aim_at(i, FX(R_CX) + (PX(me->p) >= FX(R_CX) ? FX(4) : -FX(4)), LINE(me->side) - INTO(me->side) * FX(9));
}

enum { AUTO, ATTACK };

/* where skater i goes next, foe being the one to mind (CPUBrain.decide). It's
 * worked out as if attacking down the ice; for your teammate that's turned over */
static void decide(int i, int foe, int mode)
{
	struct skater *me = &G.sk[i], *you = &G.sk[foe];
	const int over = me->side == YOU;
	const struct level *B = over ? mate_level : L;
	const u16 charges = over ? D->charges : B->charges;
#define Y(y)	(over ? FX(R_TOP + R_BOTTOM) - (y) : (y))
	i16 mx = PX(me->p), my = Y(PY(me->p)), kx = PX(G.pk), ky = Y(PY(G.pk)), vy = over ? -G.pv.y : G.pv.y;
	i16 yx = PX(you->p), yy = Y(PY(you->p)), px, py, ax, ay, along, far, tx, ty;
	int attack;
	i32 to;
	vec n, u;

	to = kx + ((i32)G.pv.x * B->look >> 8);
	px = CLAMP(to, FX(R_LEFT + 2), FX(R_RIGHT - 2));
	to = ky + ((i32)vy * B->look >> 8);
	py = CLAMP(to, FX(R_TOP + 2), FX(R_BOTTOM - 2));
	far = norm(px - mx, py - my, &u);
	attack = mode == ATTACK || py < B->line;
	if (!attack && ABS(G.pv.x) < VEL(30) && ABS(vy) < VEL(30) && norm(G.pv.x, vy, &n) < VEL(30))
		attack = far < ((i32)dist(px, py, yx, yy) * B->chase >> 8);

	/* the harder levels often go right at whoever has it */
	if (charges && puck_dist(foe) < PLAYABLE) {
		i32 c = attack ? charges : dist(yx, yy, mx, my) < FX(30) ? charges * 7u / 10 : 0;

		if (rnd(&G.seed) < c) {
			norm(kx - mx, ky - my, &n);
			tx = kx + (n.x >> 4);	/* (4 units through it) */
			ty = ky + (n.y >> 4);
			goto there;
		}
	}
	if (!attack) {
		/* between the puck and the net */
		i16 d = norm(kx - FX(R_CX), ky - FX(LINE_TOP), &n);

		d = MUL(d, 115) >> 8;
		d = CLAMP(d, FX(9), FX(16));
		tx = FX(R_CX) + (BY_ONE(MUL(n.x, d)));
		ty = FX(LINE_TOP) + (BY_ONE(MUL(n.y, d)));
		goto there;
	}
	/* get behind the puck on the line to the goal, then drive through it; a
	 * puck on the boards is dug out toward the slot first */
	if (board_distance(px, py) > -FX(4)) {
		ax = FX(R_CX);
		ay = py + FX(25) < FX(LINE_BOT - 8) ? py + FX(25) : FX(LINE_BOT - 8);
	} else {
		ax = FX(R_CX) + G.m[i].aim;
		ay = FX(LINE_BOT + 2);
	}
	norm(ax - px, ay - py, &n);
	along = DOT(px - mx, py - my, n);
	if (along < 0) {
		/* the wrong side of it: swing around */
		i16 side = MUL(mx - px, -n.y) + MUL(my - py, n.x) >= 0 ? 1 : -1;

		tx = px + side * (i16)(BY_ONE(MUL(-n.y, FX(8)))) - (i16)(BY_ONE(MUL(n.x, FX(6))));
		ty = py + side * (i16)(BY_ONE(MUL(n.x, FX(8)))) - (i16)(BY_ONE(MUL(n.y, FX(6))));
	} else if (far < FX(6) || along > (i16)(MUL(far, B->strike) >> 8)) {
		tx = px + (i16)(BY_ONE(MUL(n.x, FX(8))));
		ty = py + (i16)(BY_ONE(MUL(n.y, FX(8))));
	} else {
		tx = px - (i16)(BY_ONE(MUL(n.x, FX(8))));
		ty = py - (i16)(BY_ONE(MUL(n.y, FX(8))));
	}
there:
	G.m[i].goal_t.x = tx;
	G.m[i].goal_t.y = Y(ty);
#undef Y
}

/* skater i where it last decided to go, deciding again now and then */
static void brain(int i, int foe, int mode)
{
	struct mind *m = &G.m[i];

	m->think -= DUO ? 2 : 1;	/* (in 2-on-2 they think every other step) */
	if (m->think <= 0) {
		m->think = (i16)(MUL((SIDE(i) == YOU ? mate_level : L)->think, rnd_in(&G.seed, 205, 307)) >> 8);
		decide(i, foe, mode);
	}
	aim_at(i, m->goal_t.x, m->goal_t.y);
}

static int lane_in(int i);

/* with the puck in the slot a CPU skater may shoot, looking a few times a
 * second: 1 if it did */
static int cpu_shoots(int i)
{
	struct skater *me = &G.sk[i];

	if (net_empty(YOU) && !G.m[i].idea && PY(me->p) > FX(R_CY) && has_puck(i) && can_play(i)) {
		/* your net's empty: past center with a clear lane, it lets one go */
		G.m[i].idea = SECS(.25) + 1;
		if (!lane_in(i) || rnd(&G.seed) >= CH(.3))
			return 0;
		shoot(i, L->shot, L->aim, 0);
		return 1;
	}
	if (G.m[i].idea || PY(me->p) <= FX(62) || ABS(PX(me->p) - FX(R_CX)) >= FX(22) ||
	    !has_puck(i) || !can_play(i) || !sees_net(i))
		return 0;
	G.m[i].idea = SECS(.25) + 1;
	if (rnd(&G.seed) >= L->shoots)
		return 0;
	shoot(i, L->shot, MUL(L->aim, 154) >> 8, 0);
	return 1;
}

/* ---- playing together (Teamwork.swift) ---- */

/* a spot ahead of a skater, by a fifth of a second */
static void ahead_of(int i, vec *a)
{
	a->x = PX(G.sk[i].p) + (i16)(MUL(G.sk[i].v.x, 192) >> 8);
	a->y = PY(G.sk[i].p) + (i16)(MUL(G.sk[i].v.y, 192) >> 8);
}

/* nobody on that side near the line from a to (x, y) */
static int lane_clear(const vec *a, i16 x, i16 y, int side)
{
	const i16 near = FX(6);
	vec n;
	i16 len = norm(x - a->x, y - a->y, &n);
	int i;

	EACH(i, side) {
		i16 dx = PX(G.sk[i].p) - a->x, dy = PY(G.sk[i].p) - a->y, along = DOT(dx, dy, n), off;

		if (along < -near || along > len + near)
			continue;
		if (along >= 0 && along <= len)
			off = (MUL(dx, n.y) - MUL(dy, n.x)) >> 14;
		else if (along < 0)
			off = dist(dx, dy, 0, 0);
		else
			off = dist(PX(G.sk[i].p), PY(G.sk[i].p), x, y);
		if (ABS(off) < near)
			return 0;
	}
	return 1;
}

/* ... and from skater i to the net it shoots at */
static int lane_in(int i)
{
	vec a;

	a.x = PX(G.sk[i].p), a.y = PY(G.sk[i].p);
	return lane_clear(&a, FX(R_CX), LINE(SIDE(i)), SIDE(i) ^ 1);
}

/* ... and from skater i to skater j */
static int lane_to(int i, int j)
{
	vec a;

	a.x = PX(G.sk[i].p), a.y = PY(G.sk[i].p);
	return lane_clear(&a, PX(G.sk[j].p), PY(G.sk[j].p), SIDE(i) ^ 1);
}

/* a pass from the puck to skater j should get there */
static int pass_is_on(int j)
{
	vec a;

	a.x = PX(G.pk), a.y = PY(G.pk);
	return lane_clear(&a, PX(G.sk[j].p), PY(G.sk[j].p), SIDE(j) ^ 1) &&
	       room(SIDE(j) ^ 1, PX(G.sk[j].p), PY(G.sk[j].p)) >= FX(5);
}

/* the best open spot near *w for skater i to take a pass at: a clear lane
 * first, then the most room from the other side. It looks four times a second */
static void open_spot(int i, vec *w)
{
	static const vec way[8] = {
		{ FX(1), 0 }, { FX(.7071), FX(.7071) }, { 0, FX(1) }, { FX(-.7071), FX(.7071) },
		{ FX(-1), 0 }, { FX(-.7071), FX(-.7071) }, { 0, FX(-1) }, { FX(.7071), FX(-.7071) }
	};
	struct mind *m = &G.m[i];
	const int them = SIDE(i) ^ 1;
	vec k, was, best;
	i16 top = -32767;
	int j;

	m->open_wait -= DUO ? 2 : 1;
	if (m->open_wait > 0) {
		w->x += m->open_off.x, w->y += m->open_off.y;
		return;
	}
	was.x = w->x + m->open_off.x, was.y = w->y + m->open_off.y;
	k.x = PX(G.pk), k.y = PY(G.pk);
	best = *w;
	for (j = 0; j < 17; j++) {
		const i16 reach = j > 8 ? 15 : j ? 8 : 0;
		i16 x = w->x, y = w->y, v, d;

		if (j) {
			x += way[(j - 1) & 7].x * reach, y += way[(j - 1) & 7].y * reach;
			if (board_distance(x, y) >= -(BODY + FX(2)))
				continue;
		}
		v = -(reach * FX(.6));
		d = dist(x, y, k.x, k.y);
		if (d < FX(14))
			v -= FX(14) - d;
		d = room(them, x, y);
		v += d < FX(14) ? d : FX(14);
		if (ABS(was.x - x) < FX(4) && ABS(was.y - y) < FX(4))	/* (no dithering between two) */
			v += FX(3);
		if (v + FX(20) > top && lane_clear(&k, x, y, them))
			v += FX(20);
		if (v > top)
			top = v, best.x = x, best.y = y;
	}
	m->open_off.x = best.x - w->x, m->open_off.y = best.y - w->y;
	m->open_wait = SECS(.25);
	*w = best;
}

/* a spot no nearer you than gap, on the line from you to it */
static void spread_out(vec *w, i16 gap)
{
	const i16 yx = PX(G.sk[0].p), yy = PY(G.sk[0].p), r = BODY + FX(2);
	vec n;
	i16 d = norm(w->x - yx, w->y - yy, &n);
	i32 x, y;

	if (d >= gap)
		return;
	if (d <= FX(2) && norm(FX(R_CX) - yx, FX(LINE_BOT) - yy, &n) <= FX(1))
		n.x = 0, n.y = ONE;
	x = yx + (BY_ONE(MUL(n.x, gap)));
	y = yy + (BY_ONE(MUL(n.y, gap)));
	w->x = CLAMP(x, FX(R_LEFT) + r, FX(R_RIGHT) - r);
	w->y = CLAMP(y, FX(R_TOP) + r, FX(R_BOTTOM) - r);
	/* squeezed against the boards: across the ice instead */
	if (dist(w->x, w->y, yx, yy) < (i16)(MUL(gap, 179) >> 8)) {
		w->x = yx < FX(R_CX) ? yx + gap : yx - gap;
		w->x = CLAMP(w->x, FX(R_LEFT) + r, FX(R_RIGHT) - r);
	}
}

/* your teammate to *w, stepping around you rather than through you */
static void mate_to(const vec *w, i16 near)
{
	const i16 mx = PX(G.sk[MATE].p), my = PY(G.sk[MATE].p), yx = PX(G.sk[0].p);
	vec n, to, side;
	i16 d = norm(mx - yx, my - PY(G.sk[0].p), &n), k, push;

	if (d >= near) {
		aim_at(MATE, w->x, w->y);
		return;
	}
	if (d <= FX(.5))
		n.x = yx < FX(R_CX) ? ONE : -ONE, n.y = 0;
	norm(w->x - mx, w->y - my, &to);
	k = DOT(n.x, n.y, to);
	side.x = n.x - (BY_ONE(MUL(to.x, k)));
	side.y = n.y - (BY_ONE(MUL(to.y, k)));
	if (norm(side.x, side.y, &side) > ONE / 5)
		n = side;
	push = near - d;
	push = push > FX(16) ? FX(40) : (push * 5) >> 1;
	aim_at(MATE, mx + (BY_ONE(MUL(to.x, FX(10)))) + (BY_ONE(MUL(n.x, push))), my + (BY_ONE(MUL(to.y, FX(10)))) + (BY_ONE(MUL(n.y, push))));
}

/* a pass, and off to the net for one back */
static void give_and_go(int i, int j, i16 error)
{
	kick(i, j, error);
	G.m[i].dash = SECS(1.5);
}

/* you've called for it and skater i has it: at once if the lane's clear, else a
 * step to one that is, and then whatever happens */
static void answer_call(int i)
{
	struct skater *me = &G.sk[i];
	const i16 yx = PX(G.sk[0].p), yy = PY(G.sk[0].p);
	static const i8 step[4] = { 6, -6, 12, -12 };
	vec k, n;
	i16 kx, ky, best = 0;
	int j;

	k.x = PX(G.pk), k.y = PY(G.pk);
	if (G.waiting >= SECS(.4) || lane_clear(&k, yx, yy, CPU)) {
		G.waiting = 0;
		G.call = 0;
		give_and_go(i, 0, 0);
		return;
	}
	G.waiting += 2;
	if (G.call < SECS(.1))
		G.call = SECS(.1);	/* (it's coming: the call doesn't run out now) */
	norm(yx - PX(me->p), yy - PY(me->p), &n);
	kx = k.x, ky = k.y;
	for (j = 0; j < 4 && !best; j++) {
		k.x = kx - (i16)(BY_ONE(MUL(n.y, step[j] * 256)));
		k.y = ky + (i16)(BY_ONE(MUL(n.x, step[j] * 256)));
		if (lane_clear(&k, yx, yy, CPU))
			best = step[j];
	}
	if (!best) {
		i16 ox = -(BY_ONE(MUL(n.y, FX(12)))), oy = BY_ONE(MUL(n.x, FX(12)));

		best = room(CPU, PX(me->p) + ox, PY(me->p) + oy) >= room(CPU, PX(me->p) - ox, PY(me->p) - oy) ? 1 : -1;
	}
	best = best > 0 ? FX(14) : -FX(14);
	aim_at(i, PX(me->p) - (i16)(BY_ONE(MUL(n.y, best))), PY(me->p) + (i16)(BY_ONE(MUL(n.x, best))));
	G.pv = me->v;			/* (and brings the puck along) */
}

/* in range, and it can see the net */
static int mate_in_range(i16 deep, i16 wide)
{
	struct skater *me = &G.sk[MATE];

	return PY(me->p) < deep && ABS(PX(me->p) - FX(R_CX)) < wide && sees_net(MATE);
}

/* ---- with an extra skater on ---- */

/* the other side's skater nearest to i */
static int nearest_to(int i)
{
	i16 d, least = 32767;
	int j, who = 0;

	EACH(j, SIDE(i) ^ 1) {
		d = dist(PX(G.sk[i].p), PY(G.sk[i].p), PX(G.sk[j].p), PY(G.sk[j].p));
		if (d < least)
			least = d, who = j;
	}
	return who;
}

/* skater i has the puck in the attacking end: it may feed its side's extra
 * skater, open at the far post. 1 if it did */
static int feed_extra(int i)
{
	const int x = G.extra;
	const i16 line = LINE(SIDE(i));

	if (x < 0 || x == i || SIDE(x) != SIDE(i) || !has_puck(i) || !can_play(i) ||
	    dist(PX(G.sk[x].p), PY(G.sk[x].p), FX(R_CX), line) >= FX(18) ||
	    dist(PX(G.sk[i].p), PY(G.sk[i].p), FX(R_CX), line) >= FX(42))
		return 0;
	{
		vec k;

		k.x = PX(G.pk), k.y = PY(G.pk);
		if (!lane_clear(&k, PX(G.sk[x].p), PY(G.sk[x].p), SIDE(i) ^ 1) ||
		    rnd(&G.seed) >= (DUO ? CH(.35) : CH(.175)))
			return 0;
	}
	kick(i, x, 0);
	return 1;
}

/* skater i, with the puck and its goalie pulled, gets it to an open teammate:
 * one in a better spot if it's the extra skater, or its way out of trouble.
 * You come first on your side. 1 if it passed */
static int pass_to_outlet(int i)
{
	const struct skater *s = &G.sk[i];
	const i16 line = LINE(s->side), mine = ABS(line - PY(s->p));
	i16 least = 32767;
	int j, to = -1, hurried;

	if (G.extra < 0 || SIDE((int)G.extra) != s->side || !has_puck(i) || !can_play(i))
		return 0;
	hurried = room(s->side ^ 1, PX(s->p), PY(s->p)) < FX(13);
	if (!hurried && i != G.extra)
		return 0;
	EACH(j, s->side) {
		const i16 theirs = ABS(line - PY(G.sk[j].p));

		if (j == i || theirs >= least)
			continue;
		if (!(theirs < FX(34) && ABS(PX(G.sk[j].p) - FX(R_CX)) < FX(16) && mine > FX(30)) &&
		    theirs >= mine + (hurried ? FX(6) : -FX(8)))
			continue;
		if (!pass_is_on(j))
			continue;
		to = j, least = j ? theirs : -1;
	}
	if (to < 0 || rnd(&G.seed) >= D->out_passes)
		return 0;
	give_and_go(i, to, D->out_error);
	return 1;
}

/* a CPU skater with an extra one on may pass, looking a few times a second */
static int cpu_feeds(int i)
{
	struct mind *m = &G.m[i];

	if (m->idea || m->look || !has_puck(i))
		return 0;
	m->look = SECS(.25) + 1;
	if (feed_extra(i)) {
		m->idea = SECS(.25) + 1;
		return 1;
	}
	return pass_to_outlet(i);
}

/* where skater i goes while c, of its side, has the puck and their goalie's
 * pulled: open for a pass across the ice, or to the net. 0 if that isn't the play */
static int support(int i, int c)
{
	const int side = SIDE(i);
	const i16 line = LINE(side);
	i16 left, least = 32767, d, across;
	int j, others = 0, out = -1;
	vec w;

	if (c < 0 || c == i || G.extra < 0 || SIDE((int)G.extra) != side)
		return 0;
	left = ABS(line - PY(G.sk[c].p));
	/* (you're never given a job: the others work around you) */
	EACH(j, side)
		if (j && j != c) {
			d = dist(PX(G.sk[j].p), PY(G.sk[j].p), PX(G.sk[c].p), PY(G.sk[c].p));
			if (j == G.outlet)	/* (it keeps the job unless one's clearly nearer) */
				d -= FX(8);
			if (d < least)
				least = d, out = j;
			others++;
		}
	/* (near their net, one on its own goes to it) */
	G.outlet = others == 1 && left < FX(42) ? -1 : out;
	across = PX(G.sk[c].p) < FX(R_CX) ? 1 : -1;
	if (G.outlet == i && !G.m[i].dash) {
		/* a little ahead, but never deeper than the slot */
		left -= FX(10);
		if (left < FX(24))
			left = FX(24);
		w.x = FX(R_CX) + across * FX(18);
		w.y = line - INTO(side) * left;
		open_spot(i, &w);
	} else {
		/* the far post, for a pass across or the rebound */
		w.x = FX(R_CX) + across * FX(9);
		w.y = line - INTO(side) * FX(11);
	}
	aim_at(i, w.x, w.y);
	return 1;
}

/* the extra skater: shoots from in close, passes to one in a better spot, gets
 * open or to the far post when a teammate has it, and goes after a loose puck */
static void think_extra(void)
{
	const int i = G.extra, side = SIDE(i), foe = nearest_to(i);
	struct skater *me = &G.sk[i];
	struct mind *m = &G.m[i];
	const i16 line = LINE(side);
	i16 mine;
	int j;

	if (has_puck(i)) {
		if (G.timer_by == i) {
			/* fed at the far post: straight at the net */
			G.timer_by = -1;
			shoot(i, VEL(126), FX(1.8), 0);
			return;
		}
		if (side == YOU && G.call && can_play(i)) {
			answer_call(i);
			return;
		}
		if (can_play(i) && !m->idea) {
			m->idea = SECS(.25) + 1;
			if (ABS(PX(me->p) - FX(R_CX)) < FX(22) && dist(PX(me->p), PY(me->p), FX(R_CX), line) < FX(30) &&
			    sees_net(i) && rnd(&G.seed) < (side == CPU ? L->shoots : D->shoots)) {
				if (side == CPU)
					shoot(i, L->shot, MUL(L->aim, 154) >> 8, 0);
				else
					shoot(i, VEL(105), FX(3), 0);
				return;
			}
			if (pass_to_outlet(i))
				return;
		}
		brain(i, foe, ATTACK);
		return;
	}
	if (support(i, carrier(side)))
		return;
	mine = puck_dist(i) - FX(8);
	EACH(j, side)
		if (j != i && puck_dist(j) < mine) {
			/* a teammate's closer: in front of the net, in the goalie's way */
			aim_at(i, FX(R_CX) + (PX(me->p) >= FX(R_CX) ? FX(3) : -FX(3)), line - INTO(side) * FX(9));
			return;
		}
	brain(i, foe, ATTACK);
}

/* your teammate: gets open when you have the puck, chases or covers when you
 * don't, and passes back when you call for it */
static void think_mate(void)
{
	struct skater *me = &G.sk[MATE], *you = &G.sk[0];
	struct mind *m = &G.m[MATE];
	const i16 yx = PX(you->p), yy = PY(you->p), mine = puck_dist(MATE), yours = puck_dist(0);
	const int foe = nearest_to(MATE);
	int you_have, theirs;
	i16 gap, near;
	vec w, n;

	if (G.pass_to != MATE && has_puck(MATE)) {
		if (G.call) {
			answer_call(MATE);
			return;
		}
		if (G.timer_by == MATE) {
			/* your pass just got there: straight at the net */
			G.timer_by = -1;
			if (mate_in_range(D->range + FX(8), FX(26))) {
				shoot(MATE, VEL(126), FX(1.8), 0);
				return;
			}
		}
		if (!m->idea) {
			m->idea = SECS(.3) + 1;
			/* their net's empty: in from anywhere with a clear lane */
			if (net_empty(CPU) && PY(me->p) < FX(R_CY) && lane_in(MATE) && rnd(&G.seed) < CH(.7)) {
				shoot(MATE, VEL(105), FX(3), 0);
				return;
			}
			if (feed_extra(MATE))
				return;
			/* to you if you're open; or under pressure, back to you */
			if (yy < PY(me->p) + FX(6) && lane_to(MATE, 0) && rnd(&G.seed) < D->passes) {
				give_and_go(MATE, 0, 0);
				return;
			}
			if (room(CPU, PX(me->p), PY(me->p)) < FX(13) && dist(PX(me->p), PY(me->p), yx, yy) < FX(40) &&
			    pass_is_on(0) && rnd(&G.seed) < D->passes) {
				give_and_go(MATE, 0, 0);
				return;
			}
			if (pass_to_outlet(MATE))
				return;
			if (mate_in_range(D->range, FX(22)) && rnd(&G.seed) < D->shoots) {
				shoot(MATE, VEL(100), FX(4), 0);
				return;
			}
		}
		brain(MATE, foe, ATTACK);
		return;
	}
	if (!G.call && crashing(MATE)) {
		go_crash(MATE);
		return;
	}
	theirs = carrier(CPU) >= 0;
	if (!G.call && m->dash && !theirs) {
		/* it just passed to you: to the net, across from you */
		w.x = FX(R_CX) + (yx < FX(R_CX) ? FX(12) : -FX(12));
		w.y = FX(LINE_TOP + 14);
		mate_to(&w, FX(20));
		return;
	}
	if (MORE(YOU) && support(MATE, carrier(YOU)))
		return;
	/* more room when you have the puck, or you're right on it */
	you_have = has_puck(0);
	gap = you_have || yours < FX(12) ? FX(34) : FX(26);
	near = you_have || yours < FX(12) ? FX(28) : FX(20);
	if (you_have) {
		/* open on the other half of the ice, a little ahead */
		i16 side = PX(me->p) >= FX(R_CX) ? 1 : -1;
		const i16 r = BODY + FX(2);

		if ((yx - FX(R_CX)) * side > FX(6))
			side = -side;
		w.x = FX(R_CX) + side * FX(20.9);
		if (side > 0 ? w.x < yx + FX(32) : w.x > yx - FX(32))
			w.x = yx + side * FX(32);
		w.x = CLAMP(w.x, FX(R_LEFT) + r, FX(R_RIGHT) - r);
		w.y = yy - FX(20);
		w.y = CLAMP(w.y, FX(24), FX(76));
		spread_out(&w, gap);
		open_spot(MATE, &w);
		spread_out(&w, gap);
		mate_to(&w, near);
		return;
	}
	if (G.call || (mine + D->margin < yours && yours > FX(14)) || (mine < FX(5) && yours > FX(9)) ||
	    (theirs && mine < D->forecheck && (mine <= yours || yours > FX(10)))) {
		brain(MATE, foe, ATTACK);
		return;
	}
	if (theirs && yours < FX(16)) {
		/* you're on the one with the puck: take the other, on the goal side */
		int o = 2, j;
		i16 d, least = 32767;

		/* (of three, the one nearest your net) */
		EACH(j, CPU)
			if (!has_puck(j)) {
				d = G.extra < 0 ? 0 : dist(PX(G.sk[j].p), PY(G.sk[j].p), FX(R_CX), FX(LINE_BOT));
				if (d < least)
					least = d, o = j;
			}

		ahead_of(o, &w);
		d = MUL(norm(FX(R_CX) - w.x, FX(LINE_BOT) - w.y, &n), 90) >> 8;	/* (.35) */
		if (d > FX(8))
			d = FX(8);
		aim_at(MATE, w.x + (BY_ONE(MUL(n.x, d))), w.y + (BY_ONE(MUL(n.y, d))));
		return;
	}
	w.x = PX(G.pk), w.y = PY(G.pk);
	gap = MUL(norm(FX(R_CX) - w.x, FX(LINE_BOT) - w.y, &n), 141) >> 8;	/* (.55) */
	if (gap > FX(24))
		gap = FX(24);
	w.x += BY_ONE(MUL(n.x, gap));
	w.y += BY_ONE(MUL(n.y, gap));
	spread_out(&w, yours < FX(12) ? FX(34) : FX(26));
	mate_to(&w, near);
}

/* one of the CPU's two, who minds you or your teammate */
static void think_pair(int i, int nearest)
{
	struct skater *me = &G.sk[i];
	const int man = i - G.cpu, have = has_puck(i), with = carrier(CPU), extra = MORE(CPU);
	vec n, w;
	i16 d;

	if ((extra && cpu_feeds(i)) || cpu_shoots(i))
		return;
	if (!have && has_puck(man)) {
		/* stand him up on the goal side, and go for the puck up close */
		norm(FX(R_CX) - PX(G.pk), FX(LINE_TOP) - PY(G.pk), &n);
		if (DOT(PX(me->p) - PX(G.pk), PY(me->p) - PY(G.pk), n) > FX(2) && puck_dist(i) < D->poke)
			brain(i, man, ATTACK);
		else
			aim_at(i, PX(G.pk) + (BY_ONE(MUL(n.x, FX(7.5)))), PY(G.pk) + (BY_ONE(MUL(n.y, FX(7.5)))));
	} else if (have || (with < 0 && nearest == i))
		brain(i, man, ATTACK);
	else if (crashing(i))
		go_crash(i);
	else if (extra && support(i, with))
		;
	else if (with >= 0)
		/* the other has it: open in the slot, on the far side */
		aim_at(i, FX(R_CX) + (PX(G.sk[with].p) < FX(R_CX) ? FX(16) : -FX(16)), FX(LINE_BOT - 22));
	else {
		/* shadow him: tight, on his goal side, reading where he's going */
		ahead_of(man, &w);
		d = MUL(norm(FX(R_CX) - w.x, FX(LINE_TOP) - w.y, &n), 90) >> 8;
		if (d > (w.y < FX(44) ? FX(10) : FX(7)))
			d = w.y < FX(44) ? FX(10) : FX(7);
		aim_at(i, w.x + (BY_ONE(MUL(n.x, d))), w.y + (BY_ONE(MUL(n.y, d))));
	}
}

/* of two on a side, the one farther from the puck keeps out of the other's way */
static void keep_apart(int side)
{
	int a = FIRST(side), b = a + 1, go = puck_dist(a) > puck_dist(b) ? a : b, with = go == a ? b : a;
	struct skater *s = &G.sk[go], *q = &G.sk[with];
	const i16 qx = PX(q->p), qy = PY(q->p);
	vec lane, p;

	if (!go || G.pass_to == go || (go == MATE && G.call) || dist(s->t.x, s->t.y, qx, qy) >= FX(16) || has_puck(go))
		return;
	if (norm(PX(G.pk) - qx, PY(G.pk) - qy, &lane) <= FX(1))
		lane.x = 0, lane.y = side == YOU ? -ONE : ONE;
	p.x = -lane.y, p.y = lane.x;
	a = DOT(PX(s->p) - qx, PY(s->p) - qy, p);
	if (a < 0 || (!a && qx > FX(R_CX)))
		p.x = -p.x, p.y = -p.y;
	/* (aside by .9 to .45 ahead, 16 away) */
	aim_at(go, qx + (BY_ONE(MUL(p.x, FX(14.31)))) + (BY_ONE(MUL(lane.x, FX(7.155)))),
	       qy + (BY_ONE(MUL(p.y, FX(14.31)))) + (BY_ONE(MUL(lane.y, FX(7.155)))));
}

/* every skater the computer runs decides where to go and what to do with the puck. (You are skater 0:
 * see controls) */
static void think_cpu(void)
{
	int i, near = 0;

	if (G.held_by >= 0) {
		/* a goalie has it: peel away */
		const i16 line = G.held_by == CPU ? FX(LINE_TOP) : FX(LINE_BOT), out = G.held_by == CPU ? 1 : -1;

		for (i = 1; i < G.n; i++)
			aim_at(i, FX(R_CX) + (PX(G.sk[i].p) >= FX(R_CX) ? FX(18) : -FX(18)),
			       line + out * (SIDE(i) == G.held_by ? FX(22) : FX(50)));
		return;
	}
	for (i = 1; i < G.n; i++) {
		if (G.m[i].idea)
			G.m[i].idea--;
		if (G.m[i].look)
			G.m[i].look--;
	}
	if (!DUO) {
		if (G.extra >= 0)
			think_extra();
		if ((G.extra >= 0 && cpu_feeds(1)) || cpu_shoots(1))
			return;
		if (crashing(1) && !has_puck(1))
			go_crash(1);
		else if (MORE(CPU) && support(1, carrier(CPU)))
			;
		else
			brain(1, 0, AUTO);
		return;
	}
	/* your teammate one step, the CPU's two the next: 30 times a second is
	 * as often as anyone can tell, and half the work. (An extra skater thinks
	 * with the other side, to share it out.) */
	known = THINKING;
	if (G.extra >= 0 && (int)(G.now & 1) == SIDE((int)G.extra))
		think_extra();
	if (G.now & 1) {
		think_mate();
		if (!MORE(YOU))
			keep_apart(YOU);
	} else {
		for (i = 1; i < G.n; i++)
			if (puck_dist(i) < puck_dist(near))
				near = i;
		think_pair(2, near);
		think_pair(3, near);
		if (!MORE(CPU))
			keep_apart(CPU);
	}
	known = 0;
}

/* ---- you ---- */

int charge_level(void)
{
	i16 held = G.charge - 1;	/* (1 on the step it went down) */

	if (!G.charge || held <= SECS(.15))
		return 0;
	return held >= SECS(.5) ? 256 : (held - SECS(.15)) * 256 / (SECS(.5) - SECS(.15));
}

/* the wind-up is over, without a shot */
static void cancel_charge(void)
{
	G.charge = 0;
	G.charge_lost = G.blocked = G.cradled = 0;
}

/* which side of the net your shot goes: the way you're skating, or 0 to let shoot choose */
static int aim_side(void)
{
	return G.sk[0].v.x > VEL(18) ? 1 : G.sk[0].v.x < -VEL(18) ? -1 : 0;
}

/* your shot: the longer it was wound up, the harder and truer */
static void fire(void)
{
	i16 l = charge_level();

	cancel_charge();
	if (G.phase == PH_LIVE && has_puck(0))
		shoot(0, VEL(120) + (i16)(MUL(VEL(15), l) >> 8), FX(2.5) - (i16)(MUL(FX(1.2), l) >> 8), aim_side());
}

/* the shoot key without the puck: a lunge at it. Near a CPU skater who has it, it may come loose,
 * toward their end */
static void poke(void)
{
	struct skater *me = &G.sk[0], *c;
	vec n, m;
	int there, who, i;

	/* (not with a pass on its way to your side: that's early for a shot off it) */
	if (G.poke_wait || G.m[0].bare || your_pass())
		return;
	who = -1;
	EACH(i, CPU)
		if (has_puck(i) && (who < 0 || puck_dist(i) < puck_dist(who)))
			who = i;
	there = who >= 0 && puck_dist(0) < REACH + PUCKR + FX(7) && !(DUO && has_puck(MATE));
	c = &G.sk[who < 0 ? G.cpu : who];
	G.poke_wait = SECS(.6);
	norm(PX(G.pk) - PX(me->p), PY(G.pk) - PY(me->p), &n);
	me->v.x += BY_ONE(MUL(n.x, VEL(28)));
	me->v.y += BY_ONE(MUL(n.y, VEL(28)));
	if (!there || rnd(&G.seed) > L->pokes)
		return;
	/* clear of them, and never back toward your own net */
	norm(PX(G.pk) - PX(c->p), PY(G.pk) - PY(c->p), &m);
	norm((m.x >> 1) + (n.x >> 1), (m.y >> 1) + (n.y >> 1), &m);
	if (m.y > -4915)
		m.y = -4915;
	if (ABS(m.x) < 4915)
		m.x = G.pk.x >= c->p.x ? 9830 : -9830;
	norm(m.x, m.y, &n);
	G.pv.x = c->v.x + (BY_ONE(MUL(n.x, VEL(70))));
	G.pv.y = c->v.y + (BY_ONE(MUL(n.y, VEL(70))));
	if (G.pv.y > 0)
		G.pv.y = 0;
	limit(&G.pv, PUCKMAX);
	G.m[who].fumble = SECS(.5);
	G.timer_by = -1;
	played(0);
	G.events |= EV_HIT;
}

/* winding up, the puck rides your blade; carried to their crease it fires */
static void cradle(void)
{
	struct skater *s = &G.sk[0];
	vec n;

	if (G.touch == CPU || G.blocked || G.held_by >= 0 || !has_puck(0))
		return;
	if (dist(PX(s->p), PY(s->p), FX(R_CX), FX(LINE_TOP)) < FX(18)) {
		if (G.cradled)
			fire();
		return;
	}
	if (dist(PX(s->p), PY(s->p), FX(R_CX), FX(LINE_BOT)) < FX(18))
		return;
	if (norm(PX(G.pk) - PX(s->p), PY(G.pk) - PY(s->p), &n) <= FX(.5))
		n.x = 0, n.y = -ONE;
	G.pk.x = s->p.x + (MUL(n.x, REACH + PUCKR - FX(.5)) << 2);
	G.pk.y = s->p.y + (MUL(n.y, REACH + PUCKR - FX(.5)) << 2);
	G.pv = s->v;
	hit_boards(&G.pk, &G.pv, PUCKR, 0);
	G.cradled = 1;
}

/* a step of winding up: the puck stays with you, it's called off if you lose it, and held too long it
 * goes by itself */
static void update_charge(void)
{
	if (!G.charge)
		return;
	cradle();
	if (!G.charge)
		return;
	if (has_puck(0))
		G.charge_lost = 0;
	else if (++G.charge_lost > SECS(.1)) {
		cancel_charge();
		return;
	}
	if (++G.charge > SECS(2.25))
		fire();
}

/* the keys, while play is on */
static void controls(const struct input *in)
{
	int call;
	struct skater *s = &G.sk[0];
	i16 reach = in->dx && in->dy ? FX(15.556) : FX(22);

	aim_at(0, PX(s->p) + in->dx * reach, PY(s->p) + in->dy * reach);
#ifdef TESTING
	if (engine_test_target)
		aim_at(0, engine_test_target->x, engine_test_target->y);
#endif
	if (G.phase != PH_LIVE)
		return;
	if (in->shoot && !G.was_down) {
		if (has_puck(0) && G.timer_by == 0) {
			/* right off a pass: quicker, harder and truer */
			G.timer_by = -1;
			shoot(0, VEL(132), FX(1.2), aim_side());
		} else if (has_puck(0))
			G.charge = 1, G.charge_lost = G.blocked = G.cradled = 0;
		else
			poke();
	} else if (!in->shoot && G.charge)
		fire();
	if (!DUO)
		return;
	call = in->call && !G.was_call;
	if (in->pass && !G.was_pass) {
		if (has_puck(0)) {
			cancel_charge();
			/* (to your extra skater, if only that one's open) */
			kick(0, MORE(YOU) && pass_is_on(G.extra) && !pass_is_on(MATE) ? G.extra : MATE, 0);
		} else
			call = 1;	/* (one key does both) */
	}
	if (call) {
		if (!G.call)
			G.waiting = 0;
		G.call = SECS(3);
		G.m[MATE].think = 0;
	}
}

/* ---- the draw ---- */

/* the puck drops: how soon the CPU gets a stick on it, and how hard it will pull */
static void start_draw(void)
{
	G.phase = PH_DRAW;
	G.events |= EV_DROP;
	G.drawt = 0;
	G.you_on = -1;
	G.cpu_on = rnd_in(&G.seed, L->on_lo, L->on_hi);
	G.tug = 0;
	G.sweep = 0;
	G.swing = G.swing_left = 0;
	G.swing_wait = G.cpu_on + rnd_in(&G.seed, SECS(.3), SECS(.8));
	G.steady = L->pull + rnd_in(&G.seed, -L->vary, L->vary);
}

/* how hard the CPU pulls this step (1024 = 1): steady, with a burst or a lapse now and then, which
 * come faster and bigger by grow as the draw drags on */
static i16 cpu_pull(i16 grow)	/* (grow: 256 = 1) */
{
	i16 p;

	if (G.swing_left)
		G.swing_left--;
	if (G.swing_wait)
		G.swing_wait--;
	if (!G.swing_left && !G.swing_wait) {
		int surge = rnd(&G.seed) < L->surges;
		i32 size = (i32)(surge ? L->surge : L->lull) * grow >> 8;

		size = size * rnd_in(&G.seed, 192, 320) >> 8;
		G.swing = surge ? size : -size;
		G.swing_left = surge ? SECS(.28) : SECS(.4);
		p = (i32)wait_log[rnd(&G.seed) & 31] * L->every / grow;
		G.swing_wait = G.swing_left + (p < SECS(.15) ? SECS(.15) : p);
	}
	p = G.steady;
	if (G.swing_left)
		p += G.swing;
	return p < 0 ? 0 : p;
}

/* the draw's done: the puck goes back to the winner, and play is on */
static void settle_draw(int you)
{
	i16 back = you ? 1 : -1, a = rnd_in(&G.seed, RAD(-.6), RAD(.6));

	G.phase = PH_LIVE;
	G.draws++;
	G.draws_won += you;
	if (G.poke_wait < 60)
		G.poke_wait = 60;
	G.pk.x = (i32)G.dot.x << 16;
	G.pk.y = (i32)(G.dot.y + back * FX(2)) << 16;
	G.pv.x = BY_ONE(MUL(isin(a), VEL(40)));
	G.pv.y = back * (BY_ONE(MUL(icos(a), VEL(40))));
	played(you ? 0 : G.cpu);
	G.feed[YOU] = G.feed[CPU] = -1;
	G.pass_to = you ? 0 : G.cpu;
	G.pass_feed = 0;
	G.pass_left = 60;
	G.events |= EV_HIT;
}

/* one side has it: a moment for the sweep back to be seen, then settle_draw */
static void win_draw(int you)
{
	G.sweep = SECS(.45);
	G.sweep_by = you ? YOU : CPU;
	G.tug = you ? 1 << 24 : -(1 << 24);
	G.events |= you ? EV_DRAW_WON : EV_DRAW_LOST;
}

/* a step of the tug of war. Whoever's stick is on the puck alone pulls at a set rate; with both on it,
 * it's your taps (G.pull, through a curve that favors quick ones a little less) against the CPU. After
 * two seconds it goes faster, and after six whoever is ahead wins */
static void update_draw(void)
{
	i16 over, pull;
	i32 t;
	int cpu_there;

	if (G.sweep) {
		if (!--G.sweep)
			settle_draw(G.sweep_by == YOU);
		return;
	}
	G.drawt++;
	cpu_there = G.drawt >= G.cpu_on;
	if (G.you_on < 0 && !cpu_there)
		return;
	over = G.drawt > SECS(2) ? G.drawt - SECS(2) : 0;
	if (G.you_on >= 0 && cpu_there) {
		i16 k = G.pull >> 4;

		pull = (pow8[k > 64 ? 64 : k] >> 2) - cpu_pull(256 + (i16)(MUL(over, 655) >> 8));
	} else
		pull = G.you_on >= 0 ? 1638 : -1638;	/* (alone on it: 1.6) */
	/* 1.1 a second for a pull of 1, more the longer it goes */
	t = (i32)pull * (256 + over + (over >> 1));
	G.tug += t + (t >> 8) * 44;
	if (ABS(G.tug) >= 1 << 24)
		win_draw(G.tug > 0);
	else if (G.drawt >= SECS(6))
		win_draw(G.tug > 0 || (!G.tug && (rnd(&G.seed) & 1)));
}

/* ---- the game ---- */

/* Pulling the goalie: in the third's last half minute, a side that's behind can
 * send its goalie off for an extra skater. A goal or a whistle brings the
 * goalie back, and it can go again. */

/* (while play is on or about to be: not in a break, or with the goalie already off) */
int can_pull(void)
{
	return G.goalies && G.net[YOU] == IN_NET && G.period == 3 && G.clock <= PULL_WINDOW &&
	       G.goals[CPU] > G.goals[YOU] && (G.phase == PH_LIVE || G.phase == PH_DRAW || G.phase == PH_FACEOFF);
}

/* goalie k leaves for the bench; an extra skater comes on when it gets there (move_goalies) */
static void pull_goalie(int k)
{
	if (G.held_by == k)		/* (it sets the puck down first) */
		release_held();
	G.net[k] = TO_BENCH;
	G.pulls[k]++;
	G.events |= EV_PULLED;
}

/* the CPU, behind by 1 or 2: once it has the puck or the play's in your end */
static void cpu_considers(void)
{
	const int down = G.goals[YOU] - G.goals[CPU];

	if (!G.goalies || G.net[CPU] != IN_NET || G.period != 3 || down < 1 || down > 2 ||
	    G.clock > (down == 1 ? D->pull1 : D->pull2))
		return;
	if (PY(G.pk) > FX(R_CY) || carrier(CPU) >= 0)
		pull_goalie(CPU);
}

/* on from the bench's door */
static void extra_on(int k)
{
	struct skater *s = &G.sk[G.n];
	struct mind *m = &G.m[G.n];

	if (G.extra >= 0)
		return;
	s->p.x = POS(R_LEFT + 2) + POS(2), s->p.y = k == CPU ? POS(R_CY - 7) : POS(R_CY + 7);
	s->v.x = VEL(20), s->v.y = 0;
	s->t.x = PX(s->p), s->t.y = PY(s->p);
	s->side = k;
	s->top = k ? L->top : VEL(60);
	s->acc = k ? L->acc : ACC(300);
	m->think = m->idea = m->fumble = m->bare = m->crash = m->dash = m->look = m->open_wait = 0;
	m->open_off.x = m->open_off.y = 0;
	G.extra = G.n++;
	G.outlet = -1;
	G.next[k == YOU ? G.cpu - 1 : 2 * G.side - 1] = G.extra;
	G.next[(int)G.extra] = -1;
	new_aim(G.extra);
}

/* off again: always the last one, so nobody else's number changes */
static void extra_off(void)
{
	int i;

	if (G.extra < 0)
		return;
	if (G.pass_to == G.extra)
		G.pass_to = -1;
	if (G.timer_by == G.extra)
		G.timer_by = -1;
	for (i = 0; i < 2; i++) {
		if (G.latest[i] == G.extra)
			G.latest[i] = i ? G.cpu : 0;
		if (G.feed[i] == G.extra)
			G.feed[i] = -1;
	}
	G.extra = G.outlet = -1;
	G.n = 2 * G.side;
	G.next[G.cpu - 1] = G.next[G.n - 1] = -1;
}

/* goalies on their way, 46 units a second */
static void move_goalies(void)
{
	int k;

	for (k = 0; k < 2; k++) {
		struct goalie *g = &G.go[k];
		const int off = G.net[k] == TO_BENCH;
		i16 x = off ? FX(R_LEFT + 2) : FX(R_CX), y;
		vec n;

		if (!off && G.net[k] != TO_NET)
			continue;
		if (off)
			y = k == CPU ? FX(R_CY - 7) : FX(R_CY + 7);
		else
			y = k == CPU ? FX(LINE_TOP + 3) : FX(LINE_BOT - 3);
		if (norm(x - PX(g->p), y - PY(g->p), &n) <= FX(46) / 60) {
			if (off) {
				G.net[k] = ON_BENCH;
				extra_on(k);
			} else {
				G.net[k] = IN_NET;
				goalie_home(k);
			}
			continue;
		}
		g->v.x = BY_ONE(MUL(n.x, VEL(46)));
		g->v.y = BY_ONE(MUL(n.y, VEL(46)));
		MOVE(g->p, g->v);
	}
}

/* after a goal they skate back while everyone celebrates; otherwise they're
 * straight back, and the extra skater goes off */
static void goalies_back(int skating)
{
	int k;

	if (!G.goalies)
		return;
	for (k = 0; k < 2; k++)
		if (G.net[k] != IN_NET) {
			G.net[k] = skating ? TO_NET : IN_NET;
			if (!skating)
				goalie_home(k);
		}
	if (!skating)
		extra_off();
}

/* everyone to the dot, and a puck dropped there after about wait */
static void faceoff(i16 wait)
{
	G.phase = PH_FACEOFF;
	G.left = wait + rnd_in(&G.seed, 0, SECS(.45));
	cancel_charge();
}

/* the next faceoff is at center ice */
static void to_center(void)
{
	G.dot.x = FX(R_CX);
	G.dot.y = FX(R_CY);
}

/* play stops, and starts again from the dot nearest the puck */
static void stop_play(void)
{
	G.events |= EV_WHISTLE;
	goalies_back(0);
	G.pv.x = G.pv.y = 0;
	G.dot.x = PX(G.pk) < FX(R_CX) ? FX(22) : FX(62);
	G.dot.y = PY(G.pk) < FX(R_CY) ? FX(24) : FX(80);
}

/* the puck left the rink (how: OUT_OVER or OUT_GAP): a whistle and a faceoff */
static APART void puck_out(int how)
{
	G.events |= EV_OUT;
	stop_play();
	faceoff(SECS(3.4));
	G.out = how;
}

/* the puck's hit the boards, this hard: glass breaks, or it's out of the rink,
 * once in a long while. 1 if play's stopped */
static APART int glass(i16 hit)
{
	const i16 x = PX(G.pk), y = PY(G.pk);
	const int top = y < FX(R_CY);
	int pane = 0;

	/* (two panes behind each net, either side of the goal light) */
	if (top ? y <= FX(R_TOP + .1) + PUCKR : y >= FX(R_BOTTOM - .1) - PUCKR)
		pane = x >= FX(29.5) && x <= FX(39.5) ? 1 : x >= FX(44.5) && x <= FX(54.5) ? 2 : 0;
	if (pane && !top)
		pane += 2;
	if (pane && pane == G.pane && hit > VEL(30)) {
		puck_out(OUT_GAP);
		return 1;
	}
	if (pane && !G.pane && hit > VEL(90) && G.shot_by >= 0 && G.shot_high && G.shot_age < 60 &&
	    rnd(&G.seed) < (DUO ? CH(.09) : CH(.16))) {
		G.pane = pane;
		G.events |= EV_GLASS;
		stop_play();
		cancel_charge();
		G.crew = 0;
		G.phase = PH_REPAIR;
		G.left = REPAIR;
		return 1;
	}
	if (G.lift && hit > VEL(70) && (y < FX(LINE_TOP + 2) || y > FX(LINE_BOT - 2)) && rnd(&G.seed) < CH(.003)) {
		puck_out(OUT_OVER);
		return 1;
	}
	return 0;
}

/* a step of getting ready for a faceoff: everyone glides to their place around the dot, and whatever
 * was going on is forgotten */
static void line_up(void)
{
	static const i8 wing[2][2] = { { -20, 14 }, { 20, -14 } };	/* (an extra skater on the other) */
	int i;

	for (i = 0; i < G.n; i++) {
		struct skater *s = &G.sk[i];
		const int w = i != FIRST(s->side), down = s->side == YOU ? 1 : -1;
		i16 tx = G.dot.x, ty = G.dot.y;

		if (!w)
			ty += down * FX(10);
		else if (G.dot.x == FX(R_CX)) {
			tx += (i == G.extra ? -wing[s->side][0] : wing[s->side][0]) * FX(1);
			ty += wing[s->side][1] * FX(1);
		} else {
			/* (at an end's, on the hash marks toward the middle) */
			tx += (i == G.extra) == (tx < FX(R_CX)) ? -FX(9) : FX(9);
			ty += down * FX(4);
		}

		/* (a tenth of the way there each step) */
		s->p.x += MUL(tx - PX(s->p), 26) << 8;
		s->p.y += MUL(ty - PY(s->p), 26) << 8;
		s->v.x = s->v.y = 0;
		s->t.x = PX(s->p);
		s->t.y = PY(s->p);
		G.m[i].crash = G.m[i].fumble = G.m[i].dash = 0;
	}
	G.pk.x = (i32)G.dot.x << 16;
	G.pk.y = (i32)G.dot.y << 16;
	G.pv.x = G.pv.y = 0;
	G.pass_to = G.held_by = G.shot_by = G.timer_by = -1;
	G.rebound_age = 32000;
	G.still = G.pinned = G.lift = 0;
	new_sticks();
	for (i = 0; G.goalies && i < 2; i++)
		if (G.net[i] == IN_NET)
			goalie_home(i);
}

/* the end, or a shootout if it is tied */
static void finish(void)
{
	if (G.goals[YOU] == G.goals[CPU]) {
		G.events |= EV_HORN;
		shootout_start(1);
		return;
	}
	G.phase = PH_OVER;
	G.winner = G.goals[YOU] > G.goals[CPU] ? YOU : CPU;
	G.events |= EV_FINAL;
}

/* time has run out: a break, overtime, or the end */
static void end_period(void)
{
	cancel_charge();
	goalies_back(0);
	new_sticks();
	G.crew = 0;
	if (G.period < 3 || (G.period == 3 && G.goals[YOU] == G.goals[CPU])) {
		G.events |= EV_HORN;
		G.phase = PH_BREAK;
		G.left = G.period < 3 ? SECS(9.5) : SECS(2.8);
	} else
		finish();
}

int box_line(int i) { return i == G.extra ? NSKATERS - 1 + SIDE(i) : i; }

/* a goal into an empty net doesn't count against a goalie */
int save_rate(int side)
{
	const int saves = G.saves[side], shots = saves + G.goals[side ^ 1] - G.empty[side ^ 1];

	return G.had_goalies && shots > 0 ? (saves * 1000L + (shots >> 1)) / shots : -1;
}

/* (rounded, as save_rate is) */
int draw_rate(int side)
{
	const int won = side == YOU ? G.draws_won : G.draws - G.draws_won;

	return G.draws ? (won * 100 + (G.draws >> 1)) / G.draws : -1;
}

/* a goal for side: who scored, who passed, the numbers for the box score, and the celebration */
static void scored(int side)
{
	const int who = G.latest[side], from = G.feed[side];

	/* (the last one on that side to touch it, however long ago; and whoever
	 * passed, if the other side didn't put it in) */
	G.by[box_line(who)]++;
	if (from >= 0 && from != who && G.touch == side)
		G.helped[box_line(from)]++;
	G.feed[YOU] = G.feed[CPU] = -1;
	G.goals[side]++;
	G.shots[side]++;
	G.into_empty = net_empty(side ^ 1);
	G.empty[side] += G.into_empty;
	new_sticks();
	goalies_back(1);
	G.pv.x = G.pv.y = 0;
	G.pass_to = -1;
	G.call = 0;
	cancel_charge();
	/* (6 to 7, your side first, by number 67: the crowd can't help itself) */
	G.six_seven = side == YOU && who == G.wears_67 && G.goals[YOU] == 6 && G.goals[CPU] == 7;
	G.phase = PH_GOAL;
	G.left = G.six_seven ? SECS(4.6) : SECS(2.8);
	G.events_goal = side;
	G.events |= side == YOU ? EV_GOAL_YOU : EV_GOAL_CPU;
}

/* the puck's move, in one go or (fast) two */
static void move_puck(void)
{
	struct skater *s;
	int n = ABS(G.pv.x) > VEL(64) || ABS(G.pv.y) > VEL(64) ? 2 : 1, half = n - 1, i;
	i16 hit, x, y;

	while (n--) {
		G.pk.x += STEP(G.pv.x) >> half;
		G.pk.y += STEP(G.pv.y) >> half;
		/* sticks first; then the boards and nets have the last word */
		for (i = 0, s = G.sk; i < G.n; i++, s++) {
			y = PY(G.pk) - PY(s->p);
			if (ABS(y) < REACH + PUCKR)
				hit_puck(i);
		}
		if (G.goalies) {
			/* (they stay within 6 of their lines) */
			y = PY(G.pk);
			if (y < FX(LINE_TOP + 6) + PAD && G.net[CPU] == IN_NET)
				goalie_block(CPU);
			else if (y > FX(LINE_BOT - 6) - PAD && G.net[YOU] == IN_NET)
				goalie_block(YOU);
			if (G.held_by >= 0)
				return;
		}
		limit(&G.pv, PUCKMAX);
		if (OPEN_ICE(G.pk, PUCKR))
			continue;
		hit = hit_boards(&G.pk, &G.pv, PUCKR, 200);	/* (.78) */
		if (hit > VEL(25) && !G.board_gap) {
			G.events |= EV_BOARDS;
			G.board_gap = SECS(.12);
		}
		if (hit > VEL(30) && glass(hit))
			return;
		y = PY(G.pk);
		if (y < FX(LINE_TOP + 3) || y > FX(LINE_BOT - 3)) {
			int top = y < FX(R_CY);

			if (hit_posts(top, &G.pk, &G.pv, PUCKR) > VEL(8) && !G.post_gap) {
				G.events |= EV_POST;
				G.post_gap = SECS(.25);
			}
			hit_net(top, &G.pk, &G.pv, PUCKR, 1, 102);	/* (.4) */
			x = PX(G.pk);
			y = PY(G.pk);
			/* all of it across the line, inside the net */
			if (ABS(x - FX(R_CX)) < FX(6)) {
				if (y < FX(LINE_TOP - 1.5) && y > FX(LINE_TOP - NET_DEPTH)) {
					scored(YOU);
					return;
				}
				if (y > FX(LINE_BOT + 1.5) && y < FX(LINE_BOT + NET_DEPTH)) {
					scored(CPU);
					return;
				}
			}
			/* behind a net it slides out to the side */
			if ((y < FX(LINE_TOP) || y > FX(LINE_BOT)) && ABS(x - FX(R_CX)) < FX(15))
				G.pv.x += (x >= FX(R_CX) ? ACC(25) : -ACC(25)) >> half;
		}
		limit(&G.pv, PUCKMAX);
	}
	/* the ice: .62 of its speed left after a second */
	G.pv.x -= (MUL(G.pv.x, 520) + 32768) >> 16;
	G.pv.y -= (MUL(G.pv.y, 520) + 32768) >> 16;
}

/* everyone toward where they decided to go, and out of each other */
static void skate(void)
{
	struct skater *a, *b, *const end = G.sk + G.n;
	int i = 0;

	if (TWICE && !(G.now & 1))
		return;

	for (a = G.sk; a < end; a++, i++) {
		struct skater *s = a;
		i16 top = s->top;

		if (i == 0 && charge_level())
			top = MUL(top, 179) >> 8;		/* (.7) */
		else if (s->side == CPU && G.level != LEGEND) {
			i16 lead = G.goals[YOU] - G.goals[CPU];

			/* (three goals ahead it eases off; three behind it digs in) */
			if (lead <= -3)
				top = MUL(top, 225) >> 8;	/* (.88) */
			else if (lead >= 3)
				top = MUL(top, 271) >> 8;	/* (1.06) */
		}
		steer(&s->p, &s->v, &s->t, top, TWICE ? 2 * s->acc : s->acc, 13);
		move_skater(s);
	}
	for (a = G.sk; a < end; a++)
		for (b = a + 1; b < end; b++) {
			i16 dy = PY(b->p) - PY(a->p);

			if (ABS(dy) < 2 * BODY)
				collide(a, b);
		}
}

/* stuck on the boards or stopped too long: a whistle and a new faceoff */
static void watch_puck(void)
{
	i16 x = PX(G.pk), y = PY(G.pk), dx = x - G.pinned_at.x, dy = y - G.pinned_at.y;

	if (ABS(G.pv.x) < VEL(3) && ABS(G.pv.y) < VEL(3))
		G.still++;
	else
		G.still = 0;
	if (ABS(dx) > FX(8) || ABS(dy) > FX(8) || board_distance(x, y) < -FX(8)) {
		G.pinned_at.x = x;
		G.pinned_at.y = y;
		G.pinned = 0;
	} else
		G.pinned++;
	if (G.still > SECS(4) || G.pinned > SECS(6)) {
		G.events |= EV_WHISTLE;
		goalies_back(0);
		to_center();
		faceoff(SECS(1.4));
	}
}

/* a new game: everything to 0, then the level, the two sides' skaters and the first faceoff */
void engine_start(int level, int side, u32 seed)
{
	u8 *p = (u8 *)&G;
	u16 n;
	int i;

	for (n = sizeof G; n; n--)
		*p++ = 0;
	L = &levels[level];
	D = &duos[level];
	mate_level = &levels[level == LEGEND ? LEGEND : PRO];
	G.n = 2 * side;
	G.cpu = G.side = side;
	G.extra = G.outlet = G.wears_67 = -1;
	for (i = 0; i < G.n; i++)
		G.next[i] = i + 1 == side || i + 1 == G.n ? -1 : i + 1;
	G.level = level;
	G.seed = seed ? seed : 1;
	/* Rookie 1-on-1 has open nets */
	G.had_goalies = G.goalies = level != ROOKIE || side == 2;
	G.latest[CPU] = side;
	G.feed[YOU] = G.feed[CPU] = -1;
	G.period = 1;
	G.clock = PERIOD;
	G.winner = -1;
	for (i = 0; i < G.n; i++) {
		struct skater *s = &G.sk[i];

		s->side = i >= side;
		s->top = s->side ? L->top : i ? VEL(60) : VEL(64);
		s->acc = s->side ? L->acc : i ? ACC(300) : ACC(320);
		s->p.x = i == FIRST(s->side) ? POS(R_CX) : s->side ? POS(R_CX + 20) : POS(R_CX - 20);
		s->p.y = i == FIRST(s->side) ? (s->side ? POS(R_CY - 10) : POS(R_CY + 10)) : s->side ? POS(R_CY - 14) : POS(R_CY + 14);
	}
	if (!side) {
		shootout_start(0);
		return;
	}
	to_center();
	faceoff(SECS(3.6));
	line_up();
}

/* one step off a timer that stops at 0 */
#define DOWN(x)	((x) ? (x)-- : 0)

/* one 60th of a second of the game, with your keys as they are now. What happened is in G.events */
void engine_step(const struct input *in)
{
	int i;

	G.now++;
	G.events = 0;
	DOWN(G.save_gap);
	DOWN(G.post_gap);
	DOWN(G.board_gap);
	DOWN(G.hit_gap);
	DOWN(G.check_gap);
	DOWN(G.poke_wait);
	if (G.so) {
		shootout_step(in);
		G.was_down = in->shoot;
		return;
	}
	/* every tap pulls at the draw; the pull fades */
	G.pull -= (u32)G.pull * 3048 >> 16;
	if (in->shoot && !G.was_down) {
		G.pull += 402;
		if (G.phase == PH_DRAW && !G.sweep && G.you_on < 0)
			G.you_on = G.drawt;
	}
	if (in->pull && !G.was_pull && can_pull())
		pull_goalie(YOU);
	switch (G.phase) {
	case PH_FACEOFF:	/* they skate to the dot, and wait for the puck */
		line_up();
		move_goalies();
		if (--G.left <= 0) {
			G.out = G.bits_left = 0;
			start_draw();
			for (i = 1; i < G.n; i++) {
				G.m[i].think = 0;
				new_aim(i);
			}
		}
		break;
	case PH_DRAW:		/* the tug of war */
		update_draw();
		break;
	case PH_LIVE:		/* play: timers, then who wants what, then everyone moves, then the puck */
		G.clock--;
		for (i = 0; i < G.n; i++) {
			DOWN(G.m[i].fumble);
			DOWN(G.m[i].crash);
			DOWN(G.m[i].dash);
			if (G.m[i].bare && !--G.m[i].bare && !i)
				G.events |= EV_STICK;
		}
		DOWN(G.bits_left);
		DOWN(G.lift);
		DOWN(G.call);
		if (G.timer_by >= 0 && --G.timer_left <= 0)
			G.timer_by = -1;
		if (G.shot_age < 32000)
			G.shot_age++;
		if (G.rebound_age < 32000)
			G.rebound_age++;
		if (G.pass_to >= 0 && --G.pass_left <= 0)
			G.pass_to = -1;
		controls(in);
		cpu_considers();
		think_cpu();
		if (G.goalies) {
			if (G.net[CPU] == IN_NET && (!TWICE || G.now & 1))
				think_goalie(CPU);
			if (G.net[YOU] == IN_NET && (!TWICE || !(G.now & 1)))
				think_goalie(YOU);
			move_goalies();
		}
		skate();
		if (G.held_by >= 0) {
			struct goalie *g = &G.go[(int)G.held_by];
			int out = G.held_by == CPU ? 1 : -1;

			G.pk.x = g->p.x + out * POS(2.5);
			G.pk.y = g->p.y + out * POS(.8);
			if (--G.held_left <= 0)
				release_held();
		} else
			move_puck();
		if (G.phase != PH_LIVE)
			break;
		update_charge();
		if (G.clock <= 0)
			end_period();
		else
			watch_puck();
		break;
	case PH_GOAL:		/* everyone celebrates; you can still skate */
		controls(in);
		move_goalies();
		skate();
		if (--G.left <= 0) {
			goalies_back(0);
			if (G.period >= OVERTIME)
				finish();
			else if (G.clock <= 0)
				end_period();
			else {
				to_center();
				faceoff(SECS(1.4));
			}
		}
		break;
	case PH_REPAIR:		/* new glass goes in */
		line_up();
		move_goalies();
		if (++G.crew >= FIXED)
			G.pane = 0;
		/* (skipped before that, and it stays broken) */
		if (--G.left <= 0 || (G.crew > SECS(.5) && in->shoot && !G.was_down))
			faceoff(SECS(1.4));
		break;
	case PH_BREAK:		/* between periods */
		/* (a crew's out with the ice resurfacer) */
		if (G.period < 3 && ++G.crew >= SECS(6))
			G.pane = 0;
		if (--G.left <= 0) {
			G.period++;
			G.clock = PERIOD;
			to_center();
			faceoff(SECS(3.6));
		}
		break;
	}
	G.was_down = in->shoot;
	G.was_pass = in->pass;
	G.was_call = in->call;
	G.was_pull = in->pull;
}
