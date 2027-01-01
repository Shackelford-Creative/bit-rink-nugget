/* engine.c: see engine.h */
#include "engine.h"
#include "tables_draw.h"

struct game G;
#ifdef TESTING
vec *engine_test_target;	/* the test player skates to a spot, as touch does */
#endif

#define PX(p)	((i16)((p).x >> 16))	/* a pos's x and y as fx */
#define PY(p)	((i16)((p).y >> 16))

#define BODY	FX(3.5)
#define REACH	FX(4.5)
#define PUCKR	FX(1.5)
#define PLAYABLE	(REACH + PUCKR + FX(3.5))
#define CREASE	FX(6)
#define PUCKMAX	VEL(135)

/* a chance, for rnd() < CH(x) */
#define CH(x)	((u16)((x) * 65535))

/* each level (Difficulty.swift): speeds as vel, distances as fx, times in steps */
struct level {
	i16 top, acc, think, aim, bias, look;
	i16 on_lo, on_hi;		/* the draw: getting a stick on the puck */
	i16 pull, vary, surge, lull, every;	/* (a pull of 1 is 1024) */
	u16 surges, shoots;
	i16 shot, line;
	u16 charges, pokes;
	i16 chase, strike;		/* 256 = 1 */
	u16 crashes;
	i16 rebounds;			/* 1024 = 1 */
	i16 g_track, g_lunge, g_react, g_error, g_angle;	/* their goalie */
};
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
static const struct level *L;

/* ---- shapes ---- */

/* how far outside the boards' inner edge (negative: on the ice) */
i16 board_distance(i16 x, i16 y)
{
	i16 qx = ABS(x - FX(R_CX)) - FX((R_RIGHT - R_LEFT) / 2 - R_CORNER);
	i16 qy = ABS(y - FX(R_CY)) - FX((R_BOTTOM - R_TOP) / 2 - R_CORNER);
	vec n;

	if (qx > 0 && qy > 0)
		return norm(qx, qy, &n) - FX(R_CORNER);
	return (qx > qy ? qx : qy) - FX(R_CORNER);
}

/* v, going into a wall whose way out is n at speed vn, comes back at bounce (256 = 1) */
static void rebound(vec *v, const vec *n, i16 vn, i16 bounce)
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

static i16 dist(i16 ax, i16 ay, i16 bx, i16 by)
{
	vec n;

	return norm(ax - bx, ay - by, &n);
}

static i16 puck_dist(int i)
{
	return dist(PX(G.pk), PY(G.pk), PX(G.sk[i].p), PY(G.sk[i].p));
}

int has_puck(int i)
{
	i16 dx = PX(G.pk) - PX(G.sk[i].p), dy = PY(G.pk) - PY(G.sk[i].p);

	if (G.held_by >= 0 || ABS(dx) >= PLAYABLE || ABS(dy) >= PLAYABLE)
		return 0;
	return puck_dist(i) < PLAYABLE;
}

static int can_play(int i) { return i != 1 || !G.fumble; }

/* the line a side shoots at, and which way is into that net */
#define LINE(side)	((side) == YOU ? FX(LINE_TOP) : FX(LINE_BOT))
#define INTO(side)	((side) == YOU ? -1 : 1)

/* a target kept on the ice and out of the other side's crease */
static void aim_at(int i, i16 x, i16 y)
{
	struct skater *s = &G.sk[i];
	i16 line = LINE(s->side), m = CREASE + FX(1.5);
	vec n;

	x = CLAMP(x, FX(R_LEFT) + BODY, FX(R_RIGHT) - BODY);
	y = CLAMP(y, FX(R_TOP) + BODY, FX(R_BOTTOM) - BODY);
	if ((s->side == YOU ? y > line : y < line) && ABS(y - line) < m && ABS(x - FX(R_CX)) < m &&
	    norm(x - FX(R_CX), y - line, &n) < m) {
		if (!n.x && !n.y)
			n.y = s->side == YOU ? ONE : -ONE;
		x = FX(R_CX) + (MUL(n.x, m) >> 14);
		y = line + (MUL(n.y, m) >> 14);
	}
	s->t.x = x;
	s->t.y = y;
}

/* ---- skating ---- */

/* toward t: speed in proportion to how far (gain in eighths), no faster than
 * top, changing by no more than acc */
static void steer(const pos *p, vec *v, const vec *t, i16 top, i16 acc, i16 gain)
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

/* a step's worth of a speed, as a pos */
#define STEP(v)	((i32)(v) << 16 >> 4)
#define MOVE(p, v)	((p).x += STEP((v).x), (p).y += STEP((v).y))

static void move_skater(struct skater *s)
{
	i16 line = LINE(s->side), m = CREASE + FX(1.5), dx, dy, vn;
	vec n;

	MOVE(s->p, s->v);
	hit_boards(&s->p, &s->v, BODY, 38);	/* (.15) */
	if (PY(s->p) < FX(LINE_TOP) + BODY)
		hit_net(1, &s->p, &s->v, BODY, 0, 26);
	else if (PY(s->p) > FX(LINE_BOT) - BODY)
		hit_net(0, &s->p, &s->v, BODY, 0, 26);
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
		if (-rel > VEL(35) && !G.check_gap) {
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
	i16 x = PX(G.sk[i].p) + (MUL(n->x, REACH + PUCKR) >> 14);
	i16 y = PY(G.sk[i].p) + (MUL(n->y, REACH + PUCKR) >> 14);

	if (board_distance(x, y) < -PUCKR && !path_blocked(&x, &y)) {
		G.pk.x = (i32)x << 16;
		G.pk.y = (i32)y << 16;
	}
}

/* skater i could put it on net from here */
static int sees_net(int i)
{
	struct skater *s = &G.sk[i];
	i16 line = LINE(s->side), x, y;
	vec n;

	if (s->side == YOU ? PY(G.pk) <= line : PY(G.pk) >= line)
		return 0;
	norm(FX(R_CX) - PX(s->p), line + INTO(s->side) * FX(2) - PY(s->p), &n);
	x = PX(s->p) + (MUL(n.x, REACH + PUCKR) >> 14);
	y = PY(s->p) + (MUL(n.y, REACH + PUCKR) >> 14);
	return !path_blocked(&x, &y);
}

/* (a fresh spot in the goal mouth, leaning away from you) */
static void new_aim(void)
{
	i16 away = PX(G.sk[0].p) > FX(R_CX) ? -L->bias : L->bias;

	away += rnd_in(&G.seed, -L->aim, L->aim);
	G.aim = CLAMP(away, -FX(8), FX(8));
}

/* a shot by skater i: aimed is -1 left, 1 right, 0 for the side away from the other skater */
static void shoot(int i, i16 speed, i16 error, int aimed)
{
	struct skater *s = &G.sk[i], *o = &G.sk[i ^ 1];
	i16 line = LINE(s->side), range, spread, x, high;
	vec n;

	if (!aimed)
		aimed = PX(o->p) > FX(R_CX) ? -1 : 1;
	range = dist(PX(s->p), PY(s->p), FX(R_CX), line);
	/* farther out, or with a skater on you, it's less accurate */
	spread = error;
	if (range > FX(12))
		spread += MUL(range - FX(12), 41) >> 8;
	if (dist(PX(s->p), PY(s->p), PX(o->p), PY(o->p)) < FX(9))
		spread += FX(2.5);
	x = FX(R_CX) + aimed * FX(3.3) + rnd_in(&G.seed, -spread, spread);
	line += INTO(s->side) * FX(2);
	norm(x - PX(s->p), line - PY(s->p), &n);
	puck_to_front(i, &n);
	norm(x - PX(G.pk), line - PY(G.pk), &n);
	G.pv.x = MUL(n.x, speed) >> 14;
	G.pv.y = MUL(n.y, speed) >> 14;
	G.touch = G.control = s->side;
	/* harder shots ride up more often: (speed - 60) / 100, .15 to .65 */
	high = (speed - VEL(60)) / (VEL(100) / 64);
	high = CLAMP(high, 10, 42);
	G.shot_high = (rnd(&G.seed) & 63) < high;
	G.shot_by = s->side;
	G.shot_from.x = PX(s->p);
	G.shot_from.y = PY(s->p);
	G.shot_age = 0;
	G.pass_to = -1;
	/* (in 1-on-1 the CPU may follow its own shot in) */
	if (i && rnd(&G.seed) < L->crashes)
		G.crash = SECS(1.4);
	G.events |= EV_SHOT;
}

static void hit_puck(int i)
{
	struct skater *s = &G.sk[i];
	i16 dx = PX(G.pk) - PX(s->p), dy = PY(G.pk) - PY(s->p), d, rel, x, y;
	const i16 m = REACH + PUCKR;
	vec n;

	if (ABS(dx) >= m || ABS(dy) >= m || !can_play(i))
		return;
	d = norm(dx, dy, &n);
	if (d >= m)
		return;
	if (!d)
		n.y = s->side == YOU ? -ONE : ONE;
	x = PX(s->p) + (MUL(n.x, m) >> 14);
	y = PY(s->p) + (MUL(n.y, m) >> 14);
	path_blocked(&x, &y);
	G.pk.x = (i32)x << 16;
	G.pk.y = (i32)y << 16;
	rel = DOT(G.pv.x - s->v.x, G.pv.y - s->v.y, n);
	if (rel >= 0)
		return;
	if (G.pass_to == i) {
		/* soft hands: taken, not knocked away */
		G.pv.x = s->v.x + (MUL(n.x, VEL(4)) >> 14);
		G.pv.y = s->v.y + (MUL(n.y, VEL(4)) >> 14);
		G.pass_to = -1;
	} else {
		rebound(&G.pv, &n, rel, 179);		/* (.7) */
		G.pv.x += MUL(s->v.x, 77) >> 8;		/* (.3) */
		G.pv.y += MUL(s->v.y, 77) >> 8;
	}
	rel = -rel;
	if (rel > VEL(20) && !G.hit_gap) {
		G.events |= EV_HIT;
		G.hit_gap = SECS(.12);
	}
	G.touch = s->side;
	/* a soft touch takes control; a hard shot glancing off stays the shooter's */
	if (rel < VEL(40))
		G.control = s->side;
	if (i) {
		if (G.pass_to == 0)
			G.pass_to = -1;
		new_aim();
	}
}

/* ---- goalies ---- */

#define PAD	(FX(1.6) + FX(1.3))	/* a pad and the puck */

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
		i16 x = PX(G.pk);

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
		G.pv.x = MUL(isin(a), kick) >> 14;
		G.pv.y = out * (MUL(icos(a), kick) >> 14);
		G.rebound_age = 0;
		G.rebound_off = k;
		G.events |= EV_REBOUND;
	} else
		rebound(&G.pv, n, rel, 141);		/* (.55) */
	if (!(G.events & EV_REBOUND))
		G.crash = 0;
	G.saves[k]++;
	G.shots[k ^ 1]++;
	if (!G.save_gap)
		G.events |= EV_SAVE;
	G.save_gap = SECS(.6);
	G.shot_by = -1;
}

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
	struct skater *o = &G.sk[k ^ 1];
	i16 out = k == CPU ? 1 : -1, side, a;

	side = dist(PX(o->p), PY(o->p), PX(g->p) + FX(5), PY(g->p)) >
	       dist(PX(o->p), PY(o->p), PX(g->p) - FX(5), PY(g->p)) ? 1 : -1;
	G.held_by = -1;
	G.pk.x = g->p.x + side * POS(5);
	G.pk.y = g->p.y + out * POS(1.5);
	a = rnd_in(&G.seed, RAD(1.3), RAD(1.5));
	G.pv.x = side * (MUL(isin(a), VEL(48)) >> 14);
	G.pv.y = out * (MUL(icos(a), VEL(48)) >> 14);
}

/* the puck's near a skater of the other side, in close and not just shot */
static int carried_in(int k, i16 line)
{
	struct skater *o = &G.sk[k ^ 1];
	i16 d = dist(PX(G.pk), PY(G.pk), FX(R_CX), line);

	if (G.held_by >= 0 || (k == CPU ? PY(G.pk) <= line : PY(G.pk) >= line))
		return 0;
	if (d >= (G.cradled && k == CPU ? FX(18) : FX(7)))
		return 0;
	if (G.shot_by == (k ^ 1) && G.shot_age < 60)
		return 0;
	return dist(PX(G.pk), PY(G.pk), PX(o->p), PY(o->p)) < REACH + PUCKR + FX(12);
}

static void think_goalie(int k)
{
	struct goalie *g = &G.go[k];
	i16 line = k == CPU ? FX(LINE_TOP) : FX(LINE_BOT), out = k == CPU ? 1 : -1;
	i16 track, lunge, react, error, angle, lo, hi, x, y;
	int in;

	if (k == CPU) {
		track = L->g_track, lunge = L->g_lunge, react = L->g_react;
		error = L->g_error, angle = L->g_angle;
		/* (a game that's got away from you, below Legend) */
		if (G.level != LEGEND && G.goals[CPU] >= G.goals[YOU] + 3) {
			react += (react >> 2) + (react >> 4);
			error += FX(2);
		}
	} else {
		track = VEL(10), lunge = VEL(22), react = SECS(.6), error = FX(9), angle = 102;
	}
	in = carried_in(k, line);
	g->timer--;
	if (in && g->timer > SECS(.05))
		g->timer = 0;
	if (g->timer <= 0) {
		i16 coming = -G.pv.y * out;

		g->timer = react;
		x = PX(G.pk);
		y = line + out * FX(3);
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

			x = FX(R_CX) + (i16)((MUL(PX(G.pk) - FX(R_CX), 3 * 16) / depth * angle) >> 8);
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
	steer(&g->p, &g->v, &g->t, g->top, ACC(600), 21);
	MOVE(g->p, g->v);
	g->p.x = CLAMP(g->p.x, POS(R_CX - 4), POS(R_CX + 4));
}

/* ---- the computer's skater ---- */

static int crashing(void)
{
	if (G.crash && has_puck(0))
		G.crash = 0;
	return G.crash;
}

/* where it goes next (CPUBrain.decide) */
static void decide(void)
{
	struct skater *me = &G.sk[1], *you = &G.sk[0];
	i16 mx = PX(me->p), my = PY(me->p), px, py, ax, ay, along, far, tx, ty;
	int attack, carrying;
	vec n, u;

	px = PX(G.pk) + (i16)((i32)G.pv.x * L->look >> 8);
	py = PY(G.pk) + (i16)((i32)G.pv.y * L->look >> 8);
	px = CLAMP(px, FX(R_LEFT + 2), FX(R_RIGHT - 2));
	py = CLAMP(py, FX(R_TOP + 2), FX(R_BOTTOM - 2));
	far = norm(px - mx, py - my, &u);
	attack = py < L->line;
	if (!attack && ABS(G.pv.x) < VEL(30) && ABS(G.pv.y) < VEL(30) && norm(G.pv.x, G.pv.y, &n) < VEL(30))
		attack = far < ((i32)dist(px, py, PX(you->p), PY(you->p)) * L->chase >> 8);

	/* the harder levels often go right at you when you have it */
	carrying = L->charges && puck_dist(0) < PLAYABLE;
	if (carrying) {
		i32 c = attack ? L->charges : dist(PX(you->p), PY(you->p), mx, my) < FX(30) ? L->charges * 7u / 10 : 0;

		if (rnd(&G.seed) < c) {
			norm(PX(G.pk) - mx, PY(G.pk) - my, &n);
			G.goal_t.x = PX(G.pk) + (n.x >> 4);	/* (4 units through it) */
			G.goal_t.y = PY(G.pk) + (n.y >> 4);
			return;
		}
	}
	if (!attack) {
		/* between the puck and the net */
		i16 d = norm(PX(G.pk) - FX(R_CX), PY(G.pk) - FX(LINE_TOP), &n);

		d = MUL(d, 115) >> 8;
		d = CLAMP(d, FX(9), FX(16));
		G.goal_t.x = FX(R_CX) + (MUL(n.x, d) >> 14);
		G.goal_t.y = FX(LINE_TOP) + (MUL(n.y, d) >> 14);
		return;
	}
	/* get behind the puck on the line to the goal, then drive through it; a
	 * puck on the boards is dug out toward the slot first */
	if (board_distance(px, py) > -FX(4)) {
		ax = FX(R_CX);
		ay = py + FX(25) < FX(LINE_BOT - 8) ? py + FX(25) : FX(LINE_BOT - 8);
	} else {
		ax = FX(R_CX) + G.aim;
		ay = FX(LINE_BOT + 2);
	}
	norm(ax - px, ay - py, &n);
	along = DOT(px - mx, py - my, n);
	if (along < 0) {
		/* the wrong side of it: swing around */
		i16 side = MUL(mx - px, -n.y) + MUL(my - py, n.x) >= 0 ? 1 : -1;

		tx = px + side * (i16)(MUL(-n.y, FX(8)) >> 14) - (i16)(MUL(n.x, FX(6)) >> 14);
		ty = py + side * (i16)(MUL(n.x, FX(8)) >> 14) - (i16)(MUL(n.y, FX(6)) >> 14);
	} else if (far < FX(6) || along > (i16)(MUL(far, L->strike) >> 8)) {
		tx = px + (i16)(MUL(n.x, FX(8)) >> 14);
		ty = py + (i16)(MUL(n.y, FX(8)) >> 14);
	} else {
		tx = px - (i16)(MUL(n.x, FX(8)) >> 14);
		ty = py - (i16)(MUL(n.y, FX(8)) >> 14);
	}
	G.goal_t.x = tx;
	G.goal_t.y = ty;
}

static void think_cpu(void)
{
	struct skater *me = &G.sk[1];

	if (G.held_by >= 0) {
		/* a goalie has it: peel away */
		i16 side = PX(me->p) >= FX(R_CX) ? 1 : -1;

		aim_at(1, FX(R_CX) + side * FX(18), G.held_by == CPU ? FX(LINE_TOP + 22) : FX(LINE_BOT - 50));
		return;
	}
	if (G.idea)
		G.idea--;
	if (!G.idea && PY(me->p) > FX(62) && ABS(PX(me->p) - FX(R_CX)) < FX(22) &&
	    has_puck(1) && can_play(1) && sees_net(1)) {
		G.idea = SECS(.25) + 1;
		if (rnd(&G.seed) < L->shoots) {
			shoot(1, L->shot, MUL(L->aim, 154) >> 8, 0);
			return;
		}
	}
	if (crashing() && !has_puck(1)) {
		if (G.rebound_age < SECS(1.5) && G.rebound_off == YOU && puck_dist(1) < FX(22))
			aim_at(1, PX(G.pk) + (MUL(G.pv.x, 96) >> 8), PY(G.pk) + (MUL(G.pv.y, 96) >> 8));
		else
			aim_at(1, FX(R_CX) + (PX(me->p) >= FX(R_CX) ? FX(4) : -FX(4)), FX(LINE_BOT - 9));
		return;
	}
	if (--G.think <= 0) {
		G.think = (i16)(MUL(L->think, rnd_in(&G.seed, 205, 307)) >> 8);
		decide();
	}
	aim_at(1, G.goal_t.x, G.goal_t.y);
}

/* ---- you ---- */

int charge_level(void)
{
	i16 held = G.charge - 1;	/* (1 on the step it went down) */

	if (!G.charge || held <= SECS(.15))
		return 0;
	return held >= SECS(.5) ? 256 : (held - SECS(.15)) * 256 / (SECS(.5) - SECS(.15));
}

static void cancel_charge(void)
{
	G.charge = 0;
	G.charge_lost = G.blocked = G.cradled = 0;
}

static int aim_side(void)
{
	return G.sk[0].v.x > VEL(18) ? 1 : G.sk[0].v.x < -VEL(18) ? -1 : 0;
}

static void fire(void)
{
	i16 l = charge_level();

	cancel_charge();
	if (G.phase == PH_LIVE && has_puck(0))
		shoot(0, VEL(120) + (i16)(MUL(VEL(15), l) >> 8), FX(2.5) - (i16)(MUL(FX(1.2), l) >> 8), aim_side());
}

static void poke(void)
{
	struct skater *me = &G.sk[0], *c = &G.sk[1];
	vec n, m;
	int there;

	if (G.poke_wait || G.pass_to == 0)
		return;
	there = has_puck(1) && puck_dist(0) < REACH + PUCKR + FX(7);
	G.poke_wait = SECS(.6);
	norm(PX(G.pk) - PX(me->p), PY(G.pk) - PY(me->p), &n);
	me->v.x += MUL(n.x, VEL(28)) >> 14;
	me->v.y += MUL(n.y, VEL(28)) >> 14;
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
	G.pv.x = c->v.x + (MUL(n.x, VEL(70)) >> 14);
	G.pv.y = c->v.y + (MUL(n.y, VEL(70)) >> 14);
	if (G.pv.y > 0)
		G.pv.y = 0;
	limit(&G.pv, PUCKMAX);
	G.fumble = SECS(.5);
	G.touch = G.control = YOU;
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
		if (has_puck(0))
			G.charge = 1, G.charge_lost = G.blocked = G.cradled = 0;
		else
			poke();
	} else if (!in->shoot && G.charge)
		fire();
}

/* ---- the draw ---- */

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
	G.pv.x = MUL(isin(a), VEL(40)) >> 14;
	G.pv.y = back * (MUL(icos(a), VEL(40)) >> 14);
	G.touch = G.control = you ? YOU : CPU;
	G.pass_to = you ? 0 : 1;
	G.pass_left = 60;
	G.events |= EV_HIT;
}

static void win_draw(int you)
{
	G.sweep = SECS(.45);
	G.sweep_by = you ? YOU : CPU;
	G.tug = you ? 1 << 24 : -(1 << 24);
	G.events |= you ? EV_DRAW_WON : EV_DRAW_LOST;
}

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

static void faceoff(i16 wait)
{
	G.phase = PH_FACEOFF;
	G.left = wait + rnd_in(&G.seed, 0, SECS(.45));
	G.dot.x = FX(R_CX);
	G.dot.y = FX(R_CY);
	cancel_charge();
}

static void line_up(void)
{
	int i;

	for (i = 0; i < NSKATERS; i++) {
		struct skater *s = &G.sk[i];
		i16 ty = G.dot.y + (s->side == YOU ? FX(10) : -FX(10));

		/* (a tenth of the way there each step) */
		s->p.x += MUL(G.dot.x - PX(s->p), 26) << 8;
		s->p.y += MUL(ty - PY(s->p), 26) << 8;
		s->v.x = s->v.y = 0;
		s->t.x = PX(s->p);
		s->t.y = PY(s->p);
	}
	G.pk.x = (i32)G.dot.x << 16;
	G.pk.y = (i32)G.dot.y << 16;
	G.pv.x = G.pv.y = 0;
	G.pass_to = G.held_by = G.shot_by = -1;
	G.rebound_age = 32000;
	G.crash = G.fumble = 0;
	G.still = G.pinned = 0;
	if (G.goalies) {
		goalie_home(YOU);
		goalie_home(CPU);
	}
}

static void finish(void)
{
	G.phase = PH_OVER;
	G.winner = G.goals[YOU] > G.goals[CPU] ? YOU : G.goals[CPU] > G.goals[YOU] ? CPU : -1;
	G.events |= G.winner < 0 ? EV_HORN : EV_FINAL;
}

static void end_period(void)
{
	cancel_charge();
	if (G.period < 3 || (G.period == 3 && G.goals[YOU] == G.goals[CPU])) {
		G.events |= EV_HORN;
		G.phase = PH_BREAK;
		G.left = G.period < 3 ? SECS(9.5) : SECS(2.8);
	} else
		finish();
}

static void scored(int side)
{
	G.goals[side]++;
	G.shots[side]++;
	G.pv.x = G.pv.y = 0;
	G.pass_to = -1;
	cancel_charge();
	G.phase = PH_GOAL;
	G.left = SECS(2.8);
	G.events_goal = side;
	G.events |= side == YOU ? EV_GOAL_YOU : EV_GOAL_CPU;
}

/* the puck's move, in one go or (fast) two */
static void move_puck(void)
{
	int n = ABS(G.pv.x) > VEL(64) || ABS(G.pv.y) > VEL(64) ? 2 : 1, half = n - 1, i;
	i16 hit, x, y;

	while (n--) {
		G.pk.x += STEP(G.pv.x) >> half;
		G.pk.y += STEP(G.pv.y) >> half;
		/* sticks first; then the boards and nets have the last word */
		for (i = 0; i < NSKATERS; i++)
			hit_puck(i);
		if (G.goalies) {
			goalie_block(CPU);
			goalie_block(YOU);
			if (G.held_by >= 0)
				return;
		}
		hit = hit_boards(&G.pk, &G.pv, PUCKR, 200);	/* (.78) */
		if (hit > VEL(25) && !G.board_gap) {
			G.events |= EV_BOARDS;
			G.board_gap = SECS(.12);
		}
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

static void skate(void)
{
	int i;

	for (i = 0; i < NSKATERS; i++) {
		struct skater *s = &G.sk[i];
		i16 top = s->top;

		if (i == 0 && charge_level())
			top = MUL(top, 179) >> 8;		/* (.7) */
		else if (s->side == CPU && G.level != LEGEND) {
			i16 lead = G.goals[YOU] - G.goals[CPU];

			if (lead <= -3)
				top = MUL(top, 225) >> 8;	/* (.88) */
			else if (lead >= 3)
				top = MUL(top, 271) >> 8;	/* (1.06) */
		}
		steer(&s->p, &s->v, &s->t, top, s->acc, 13);
		move_skater(s);
	}
	collide(&G.sk[0], &G.sk[1]);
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
		faceoff(SECS(1.4));
	}
}

void engine_start(int level, u32 seed)
{
	u8 *p = (u8 *)&G;
	u16 n;

	for (n = sizeof G; n--;)
		*p++ = 0;
	L = &levels[level];
	G.level = level;
	G.seed = seed ? seed : 1;
	/* Rookie 1-on-1 has open nets */
	G.goalies = level != ROOKIE;
	G.period = 1;
	G.clock = PERIOD;
	G.winner = -1;
	G.sk[0].top = VEL(64);
	G.sk[0].acc = ACC(320);
	G.sk[0].p.x = G.sk[1].p.x = POS(R_CX);
	G.sk[0].p.y = POS(R_CY + 10);
	G.sk[1].p.y = POS(R_CY - 10);
	G.sk[1].side = CPU;
	G.sk[1].top = L->top;
	G.sk[1].acc = L->acc;
	faceoff(SECS(3.6));
	line_up();
}

#define DOWN(x)	((x) ? (x)-- : 0)

void engine_step(const struct input *in)
{
	G.now++;
	G.events = 0;
	DOWN(G.save_gap);
	DOWN(G.post_gap);
	DOWN(G.board_gap);
	DOWN(G.hit_gap);
	DOWN(G.check_gap);
	DOWN(G.poke_wait);
	/* every tap pulls at the draw; the pull fades */
	G.pull -= (u32)G.pull * 3048 >> 16;
	if (in->shoot && !G.was_down) {
		G.pull += 402;
		if (G.phase == PH_DRAW && !G.sweep && G.you_on < 0)
			G.you_on = G.drawt;
	}
	switch (G.phase) {
	case PH_FACEOFF:
		line_up();
		if (--G.left <= 0) {
			start_draw();
			G.think = 0;
			new_aim();
		}
		break;
	case PH_DRAW:
		update_draw();
		break;
	case PH_LIVE:
		G.clock--;
		DOWN(G.fumble);
		DOWN(G.crash);
		if (G.shot_age < 32000)
			G.shot_age++;
		if (G.rebound_age < 32000)
			G.rebound_age++;
		if (G.pass_to >= 0 && --G.pass_left <= 0)
			G.pass_to = -1;
		controls(in);
		think_cpu();
		if (G.goalies) {
			think_goalie(CPU);
			think_goalie(YOU);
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
	case PH_GOAL:
		controls(in);
		skate();
		if (--G.left <= 0) {
			if (G.period >= OVERTIME)
				finish();
			else if (G.clock <= 0)
				end_period();
			else
				faceoff(SECS(1.4));
		}
		break;
	case PH_BREAK:
		if (--G.left <= 0) {
			G.period++;
			G.clock = PERIOD;
			faceoff(SECS(3.6));
		}
		break;
	}
	G.was_down = in->shoot;
}
