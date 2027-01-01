/* SPDX-License-Identifier: GPL-2.0-only */
/* shootout.c: best of 5, then sudden death. You shoot first in each round, at
 * the top net, and then tend the bottom one. From Bit Rink's
 * ShootoutEngine.swift, whose view of your shot is over the shooter's shoulder:
 * here it's all from above.
 *
 * It uses G's pieces, so the drawing needs nothing new: skater 0 is whoever's
 * shooting, one goalie's in the net, and the other's "on the bench". */
#include "rules.h"

#define PAD	FX(2)		/* a pad and the puck, slimmer than in a game: it leaves gaps to shoot at */
#define GLIDE	60		/* you drift up the ice by yourself, 14 a second (fx a step) */

struct shooting {		/* by level (Difficulty.swift) */
	/* their goalie: its speed following you, and going for a shot; how often it looks (whole
	 * steps, rounded up); how far off it is; how far out it stands (16ths of a unit); and how
	 * much it comes across to cut the angle (256 = all the way) */
	i16 track, lunge, react, error, out, angle;
	i16 top, shot, aim;	/* their shooter: its speed, its shot's, and how far off it is */
	u16 reads, dekes;	/* shoots for the bigger gap; cuts across first */
	i16 from, to;		/* how deep it goes before it shoots */
};
static const struct shooting shooting[3] = {
	{ VEL(20), VEL(40), 20, FX(3.5), 48, 205, VEL(40), VEL(95), FX(3.5), CH(.4), CH(.3), FX(66), FX(72) },
	{ VEL(25), VEL(52), 9, FX(1.15), 56, 256, VEL(49), VEL(119), FX(1.35), CH(.85), CH(.6), FX(69), FX(77) },
	{ VEL(28), VEL(60), 8, FX(1), 56, 256, VEL(52), VEL(125), FX(1), CH(.95), CH(.7), FX(70), FX(79) },
};
#define S	(&shooting[G.level])		/* the one being played */

#define NET	(G.so_you ? CPU : YOU)		/* whose goalie's in */
#define GOAL	(G.so_you ? FX(LINE_TOP) : FX(LINE_BOT))	/* that net's line */
#define OUT	(G.so_you ? 1 : -1)		/* out of that net */

/* the shooter's kept on the ice and out of the crease, and in front of the net */
static int keep(i16 *x, i16 *y)
{
	const i16 x0 = *x, y0 = *y, m = CREASE + FX(1.5);
	vec n;

	*x = CLAMP(*x, FX(R_LEFT) + BODY, FX(R_RIGHT) - BODY);
	*y = CLAMP(*y, FX(R_TOP) + BODY, FX(R_BOTTOM) - BODY);
	if ((*y - GOAL) * OUT <= 0)
		*x = FX(R_CX), *y = GOAL + OUT * m;
	else if (ABS(*y - GOAL) < m && ABS(*x - FX(R_CX)) < m && norm(*x - FX(R_CX), *y - GOAL, &n) < m) {
		*x = FX(R_CX) + (BY_ONE(MUL(n.x, m)));
		*y = GOAL + (BY_ONE(MUL(n.y, m)));
	}
	return *x != x0 || *y != y0;
}

/* ... and a goalie in a box at the top of its crease */
static void box(vec *t)
{
	const i16 a = GOAL + OUT * FX(2), b = GOAL + OUT * FX(6);

	t->x = CLAMP(t->x, FX(R_CX - 5), FX(R_CX + 5));
	t->y = G.so_you ? CLAMP(t->y, a, b) : CLAMP(t->y, b, a);
}

/* the puck on the shooter's blade */
static void carry(void)
{
	const struct skater *s = &G.sk[0];

	G.pk.x = s->p.x + (G.so_you ? POS(3.2) : -POS(3.2));
	G.pk.y = s->p.y + (G.so_you ? -POS(1.2) : POS(1.2));
	G.pv = s->v;
}

/* the next try: the shooter back up the ice with the puck, a goalie in the net, and what the CPU means
 * to do picked now. It begins after wait */
static void set_up(i16 wait)
{
	struct skater *s = &G.sk[0];
	struct goalie *g = &G.go[NET];
	const int left = rnd(&G.seed) & 1;

	s->side = G.so_you ? YOU : CPU;
	s->p.x = POS(R_CX), s->p.y = G.so_you ? POS(58) : POS(46);
	s->v.x = s->v.y = 0;
	s->t.x = PX(s->p), s->t.y = PY(s->p);
	s->top = G.so_you ? VEL(58) : S->top;
	s->acc = G.so_you ? ACC(300) : ACC(260);
	g->p.x = POS(R_CX);
	g->p.y = G.so_you ? POS(LINE_TOP) + ((i32)S->out << 20) : POS(LINE_BOT - 3.5);
	g->v.x = g->v.y = 0;
	g->t.x = PX(g->p), g->t.y = PY(g->p);
	g->top = G.so_you ? S->track : VEL(70);
	g->timer = 0;
	G.net[NET] = IN_NET;
	G.net[NET ^ 1] = ON_BENCH;
	G.so_shot = G.so_saved = G.charge = 0;
	G.so_time = 0;
	/* how the CPU means to go about it: down one lane, and maybe across */
	G.so_lane = left ? rnd_in(&G.seed, FX(30), FX(42)) : rnd_in(&G.seed, FX(42), FX(54));
	G.so_cut = left ? rnd_in(&G.seed, FX(46), FX(54)) : rnd_in(&G.seed, FX(30), FX(38));
	G.so_cut_at = rnd(&G.seed) < S->dekes ? rnd_in(&G.seed, FX(58), FX(66)) : FX(R_BOTTOM);
	G.so_from = rnd_in(&G.seed, S->from, S->to);
	carry();
	G.phase = PH_READY;
	G.left = wait;
}

/* (a tied game's score stays in G.goals, and the tries are counted in so_goals) */
void shootout_start(int tiebreak)
{
	G.so = 1 + tiebreak;
	G.n = 1;
	G.extra = -1;
	G.period = SHOOTOUT;
	G.clock = 0;
	G.goalies = 1;
	G.held_by = G.pass_to = G.timer_by = G.shot_by = -1;
	G.call = 0;
	G.so_you = 1;
	G.so_taken[YOU] = G.so_taken[CPU] = G.so_goals[YOU] = G.so_goals[CPU] = 0;
	G.so_marks[YOU] = G.so_marks[CPU] = 0;
	set_up(SECS(2.2));
}

/* it's over: in the first five each, once one side can't catch up; after that, when both have shot and
 * one is ahead */
static int decided(void)
{
	const int you = G.so_goals[YOU], cpu = G.so_goals[CPU], n = G.so_taken[YOU], m = G.so_taken[CPU];

	if (n <= ROUNDS && m <= ROUNDS)
		return you + (ROUNDS - n) < cpu || cpu + (ROUNDS - m) < you;
	return n == m && you != cpu;
}

/* the puck off toward (x, y) */
static void send(i16 x, i16 y, i16 speed)
{
	vec n;

	norm(x - PX(G.pk), y - PY(G.pk), &n);
	G.pv.x = BY_ONE(MUL(n.x, speed));
	G.pv.y = BY_ONE(MUL(n.y, speed));
	G.so_shot = 1;
	G.so_time = 0;
	if (G.so_you)
		G.go[CPU].timer = S->react;
	G.events |= EV_SHOT;
}

/* your shot: the way you're steering picks the corner, and straight up is
 * between the pads, which open when the goalie's sliding */
static void your_shot(int way, i16 speed)
{
	G.charge = 0;
	G.so_five = !way;
	send(FX(R_CX) + way * FX(4.4), FX(LINE_TOP - 1), speed);
}

/* how it went: 1 a goal, 0 not */
static void over(int in)
{
	const int side = G.so_you ? YOU : CPU;

	G.so_taken[side]++;
	G.so_goals[side] += in;
	G.so_marks[side] = G.so_marks[side] << 1 | in;
	G.so_out = in ? SO_GOAL : G.so_saved ? SO_SAVE : SO_MISS;
	if (in) {
		G.pv.x = G.pv.y = 0;
		if (G.so == 1)
			G.goals[side]++;
		G.events |= side == YOU ? EV_GOAL_YOU : EV_GOAL_CPU;
	} else if (G.so_saved)
		G.events |= EV_SAVE;
	G.phase = PH_TRIED;
	G.left = SECS(1.7);
}

/* a step for the shooter and the goalie, each kept where they belong */
static void move_all(void)
{
	struct skater *s = &G.sk[0];
	struct goalie *g = &G.go[NET];
	i16 x, y;
	vec b;

	steer(&s->p, &s->v, &s->t, s->top, s->acc, 13);
	MOVE(s->p, s->v);
	hit_boards(&s->p, &s->v, BODY, 38);
	x = PX(s->p), y = PY(s->p);
	if (keep(&x, &y)) {
		s->p.x = (i32)x << 16, s->p.y = (i32)y << 16;
		s->v.x >>= 1, s->v.y >>= 1;
	}
	steer(&g->p, &g->v, &g->t, g->top, ACC(600), 21);
	MOVE(g->p, g->v);
	b.x = PX(g->p), b.y = PY(g->p);
	box(&b);
	if (b.x != PX(g->p))
		g->p.x = (i32)b.x << 16, g->v.x = 0;
	if (b.y != PY(g->p))
		g->p.y = (i32)b.y << 16, g->v.y = 0;
}

/* the puck's step, in four, off the boards, the posts and the pads (live: and into the net) */
static void move_puck(int live)
{
	struct goalie *g = &G.go[NET];
	const int open = G.so_you && G.so_five && ABS(g->v.x) > VEL(12);
	int k, j;
	i16 x, y;

	for (k = 0; k < 4; k++) {
		const int top = PY(G.pk) < FX(R_CY);

		G.pk.x += STEP(G.pv.x) >> 2;
		G.pk.y += STEP(G.pv.y) >> 2;
		hit_boards(&G.pk, &G.pv, PUCKR, 200);
		if (hit_posts(top, &G.pk, &G.pv, FX(.8)) > VEL(8) && !G.post_gap) {
			G.events |= EV_POST;
			G.post_gap = SECS(.25);
		}
		hit_net(top, &G.pk, &G.pv, PUCKR, 1, 102);
		for (j = open ? 2 : -1; j < 2; j++) {
			const i16 px = PX(g->p) + j * FX(1.8);
			i16 dx = PX(G.pk) - px, dy = PY(G.pk) - PY(g->p), rel;
			vec n;

			if (ABS(dx) >= PAD || ABS(dy) >= PAD || norm(dx, dy, &n) >= PAD)
				continue;
			if (!n.x && !n.y)
				n.y = OUT * ONE;
			G.pk.x = ((i32)px << 16) + (MUL(n.x, PAD) << 2);
			G.pk.y = g->p.y + (MUL(n.y, PAD) << 2);
			rel = DOT(G.pv.x - g->v.x, G.pv.y - g->v.y, n);
			if (rel < 0) {
				rebound(&G.pv, &n, rel, 128);
				G.so_saved |= live;
			}
		}
		x = PX(G.pk) - FX(R_CX);
		y = (GOAL - PY(G.pk)) * OUT;		/* (how far past the line) */
		if (live && ABS(x) < FX(6) && y > PUCKR && y < FX(NET_DEPTH)) {
			over(1);
			return;
		}
	}
	G.pv.x -= (MUL(G.pv.x, 520) + 32768) >> 16;
	G.pv.y -= (MUL(G.pv.y, 520) + 32768) >> 16;
	if (!live || G.so_time <= SECS(.12))
		return;
	/* stopped, coming back out, wide of the net, or too long about it */
	x = PX(G.pk) - FX(R_CX);
	if (length(G.pv.x, G.pv.y) < VEL(12) || G.pv.y * OUT > VEL(5) || G.so_time > SECS(2.5) ||
	    ((PY(G.pk) - GOAL) * OUT <= 0 && ABS(x) >= FX(6)))
		over(0);
}

/* the CPU's goalie looks again every so often, as in a game: across for a shot, or out to cut the
 * angle */
static void think_goalie(void)
{
	struct goalie *g = &G.go[CPU];
	vec t;
	i32 x;

	if (--g->timer > 0)
		return;
	g->timer = S->react;
	if (G.so_shot && G.pv.y < -VEL(5)) {
		/* across to where the shot will be */
		x = PX(G.pk), t.y = PY(g->p);
		if (PY(G.pk) > t.y)
			x += (i32)G.pv.x * (t.y - PY(G.pk)) / G.pv.y;
		g->top = S->lunge;
	} else {
		/* on the line from the middle of the net to the puck */
		i16 depth = (PY(G.pk) - FX(LINE_TOP)) >> 4;

		x = FX(R_CX) + (i16)((MUL(PX(G.pk) - FX(R_CX), S->out) / (depth < 16 ? 16 : depth) * S->angle) >> 8);
		t.y = FX(LINE_TOP) + (S->out << 4);
		g->top = S->track;
	}
	x += rnd_in(&G.seed, -S->error, S->error);
	t.x = CLAMP(x, FX(R_LEFT), FX(R_RIGHT));	/* (16 bits hold that) */
	box(&t);
	g->t = t;
}

/* where x beside your goalie comes out on the goal line, seen from the puck */
static i16 past(i16 x)
{
	const i16 dy = PY(G.go[NET].p) - PY(G.pk);
	i32 at;

	if (ABS(dy) <= FX(.5))
		return x;
	at = PX(G.pk) + (i32)(x - PX(G.pk)) * (GOAL - PY(G.pk)) / dy;
	return CLAMP(at, FX(-100), FX(100));		/* (16 bits hold that) */
}

/* the middle of the bigger gap beside the goalie in the net */
i16 shootout_gap(void)
{
	const i16 lo = FX(NET_L + 1), hi = FX(NET_R - 1), at = PX(G.go[NET].p);
	i16 l = past(at - FX(3)), r = past(at + FX(3));

	if (l - lo > hi - r)
		return (lo + (l < hi ? l : hi)) >> 1;
	return ((r > lo ? r : lo) + hi) >> 1;
}

/* the CPU's shooter: down its lane, maybe across to another, and a shot from as deep as it picked (or
 * after six seconds) */
static void think_shooter(void)
{
	struct skater *s = &G.sk[0];
	i16 x = PX(s->p), y = PY(s->p);

	if (G.so_shot)
		y += FX(6);
	else {
		if (y >= G.so_from || G.so_time > SECS(6)) {
			i16 at = rnd(&G.seed) < S->reads ? shootout_gap() : rnd(&G.seed) & 1 ? FX(37.8) : FX(46.2);

			send(at + rnd_in(&G.seed, -S->aim, S->aim), FX(LINE_BOT + 1.5), S->shot);
		}
		x = y > G.so_cut_at ? G.so_cut : G.so_lane;
		y += FX(12);
	}
	keep(&x, &y);
	s->t.x = x, s->t.y = y;
}

/* the arrows: the shooter's, or the goalie's */
static void controls(const struct input *in)
{
	struct skater *s = &G.sk[0];
	const i16 reach = in->dx && in->dy ? FX(11.3) : FX(16);
	const int held = in->dx || in->dy;
	vec t;

	if (!G.so_you) {
		struct goalie *g = &G.go[YOU];

		if (!held && !G.so_held)
			return;
		t.x = PX(g->p) + in->dx * reach, t.y = PY(g->p) + in->dy * reach;
		box(&t);
		g->t = t;
		G.so_held = held;
		return;
	}
	if (G.so_shot)
		return;
	if (held || G.so_held)
		s->t.x = PX(s->p) + in->dx * reach, s->t.y = PY(s->p) + in->dy * reach;
	G.so_held = held;
	s->t.y -= GLIDE;
	keep(&s->t.x, &s->t.y);
	/* Space winds up, and letting go shoots: flat out after half a second */
	if (in->shoot && !G.was_down)
		G.charge = 1;
	else if (G.charge && (!in->shoot || ++G.charge > SECS(2.25)))
		your_shot(in->dx, G.charge > SECS(.5) ? PUCKMAX : VEL(133));
}

#ifdef TESTING
/* the test player: where it steers, and its shot */
const struct so_test *shootout_test;

/* the test player's turn, in place of controls */
static void test_controls(void)
{
	vec t = shootout_test->to;

	if (!G.so_you) {
		box(&t);
		G.go[YOU].t = t;
	} else if (!G.so_shot) {
		if (shootout_test->to.y)
			G.sk[0].t = t;
		G.sk[0].t.y -= GLIDE;
		keep(&G.sk[0].t.x, &G.sk[0].t.y);
		if (shootout_test->shoot)
			your_shot(shootout_test->way, VEL(121));
	}
}
#endif

/* one 60th of a second: getting ready, the try, or how it went */
void shootout_step(const struct input *in)
{
	switch (G.phase) {
	case PH_READY:
		if (--G.left <= 0) {
			G.phase = PH_ATTEMPT;
			G.so_held = 0;
			G.events |= EV_DROP;
		}
		break;
	case PH_ATTEMPT:
		G.so_time++;
#ifdef TESTING
		if (shootout_test)
			test_controls();
		else
#endif
			controls(in);
		if (G.so_you)
			think_goalie();
		else
			think_shooter();
		move_all();
		if (G.so_shot)
			move_puck(1);
		else {
			carry();
			if (G.so_you && PY(G.sk[0].p) <= FX(LINE_TOP + 10))
				your_shot(0, VEL(100));		/* (right up to the net: it goes by itself) */
		}
		break;
	case PH_TRIED:
		move_all();
		if (G.so_out != SO_GOAL)
			move_puck(0);
		if (--G.left > 0)
			break;
		if (decided()) {
			G.phase = PH_OVER;
			G.winner = G.so_goals[YOU] > G.so_goals[CPU] ? YOU : CPU;
			G.events |= EV_FINAL;
			break;
		}
		G.so_you ^= 1;
		set_up(SECS(1.4));
		break;
	}
}
