/* SPDX-License-Identifier: GPL-2.0-only */
/* autopilot.h: plays your side the way Bit Rink's own test player does
 * (Autopilot.swift), so the two engines' scores can be compared. */
#include <math.h>
#include <string.h>
#include "../src/engine.h"

/* its dice; when the next tap in a faceoff is due and how far apart they are; how long the draw
 * has gone on, and whether it was on at the last step */
struct auto_state { u32 dice; double next, gap; int t, was; };

/* 0 up to 1 */
static double ap_rand(struct auto_state *a) { return rnd(&a->dice) / 65536.0; }

/* a spot in Bit Rink's units */
static double UX(pos p) { return p.x / 16777216.0; }
static double UY(pos p) { return p.y / 16777216.0; }

/* the controls for this step, and where to skate (fx) in *tx, *ty: the test
 * player steers to a spot, as touch does, not by the eight ways of the keys */
static struct input autopilot(struct auto_state *a, double *tx, double *ty)
{
	struct input in = { 0 };
	double px = UX(G.pk), py = UY(G.pk), mx = UX(G.sk[0].p), my = UY(G.sk[0].p);
	double dx = 42 - px, dy = 14 - py, l = sqrt(dx * dx + dy * dy), bx, by;

	if (l > 0)
		dx /= l, dy /= l;
	if ((px - mx) * dx + (py - my) * dy < 0) {
		*tx = px + (mx < px ? -8 : 8);
		*ty = py + 6;
	} else {
		bx = px - dx * 7;
		by = py - dy * 7;
		if (hypot(mx - bx, my - by) > 3)
			*tx = bx, *ty = by;
		else
			*tx = px + dx * 8, *ty = py + dy * 8;
	}
	if (G.phase == PH_DRAW) {
		if (!a->was) {
			a->t = 0;
			a->next = 60 * (.05 + .4 * ap_rand(a));
			a->gap = 60 / (6 + 4 * ap_rand(a));
			if (G.side > 1)	/* (as balancetest.swift's 2-on-2 does) */
				a->next = 60 * (.15 + .2 * ap_rand(a)), a->gap = 7.5;
		}
		a->was = 1;
		if (a->t++ >= a->next) {
			in.shoot = !G.was_down;
			a->next = a->t - 1 + a->gap * (G.side > 1 ? 1 : .8 + .4 * ap_rand(a));
		}
		return in;
	}
	a->was = 0;
	if (G.phase != PH_LIVE)
		return in;
	if (G.side == 1) {
		if (has_puck(0) ? my < 34 && fabs(mx - 42) < 20 && ap_rand(a) < .08
				: has_puck(1) && !G.poke_wait && hypot(px - mx, py - my) < 13 && ap_rand(a) < .06)
			in.shoot = !G.was_down;
		return in;
	}
	if (has_puck(0)) {
		if (my < 34 && fabs(mx - 42) < 20 && sees_net(0) && ap_rand(a) < .08)
			in.shoot = !G.was_down;
		else if (UY(G.sk[1].p) < my - 12 && ap_rand(a) < .03)
			in.pass = !G.was_pass;
	} else if ((has_puck(2) || has_puck(3)) && !has_puck(1) && !G.poke_wait && hypot(px - mx, py - my) < 13 && ap_rand(a) < .06)
		in.shoot = !G.was_down;
	else if (has_puck(1) && UY(G.sk[1].p) > 30 && my < UY(G.sk[1].p) && ap_rand(a) < .02)
		in.call = !G.was_call;
	return in;
}

/* the shootout's test player (Tools/Tests/shootout.swift): down a lane, sometimes
 * across, at the open corner most of the time; in goal it plays the angle */
/* (lane, from and cut are picked anew for each try: taken says which it's on) */
struct so_player { u32 dice; double lane, from, wait; int cut, was; int taken; };

static double so_rand(struct so_player *p) { return rnd(&p->dice) / 65536.0; }

static void so_play(struct so_player *p)
{
	static struct so_test t;
	double x = UX(G.pk), y = UY(G.pk);

	shootout_test = &t;
	t.shoot = 0;
	if (G.so_you) {
		double sy = UY(G.sk[0].p), r;
		int way;

		if (G.so_taken[YOU] != p->taken) {
			p->taken = G.so_taken[YOU];
			p->lane = 28 + 28 * so_rand(p), p->cut = so_rand(p) < .5, p->from = 26 + 14 * so_rand(p);
		}
		t.to.y = 0;
		p->wait = 0;
		if (G.phase != PH_ATTEMPT || G.so_shot)
			return;
		if (sy < p->from) {
			r = so_rand(p);
			way = shootout_gap() > FX(42) ? 1 : -1;
			t.way = r < .7 ? way : r < .85 ? -way : 0;
			t.shoot = 1;
			return;
		}
		t.to.x = 256 * (p->cut && sy < p->from + 10 ? 84 - p->lane : p->lane);
		t.to.y = 256 * (sy - 10);
		return;
	}
	if (G.phase != PH_ATTEMPT) {
		p->wait = 0;
		t.to.x = G.go[YOU].t.x, t.to.y = G.go[YOU].t.y;
		return;
	}
	if ((p->wait -= 1 / 60.) > 0)
		return;
	p->wait = .28;
	t.to.y = 256 * 86.5;
	if (G.so_shot && G.pv.y > VEL(5)) {
		double d = UY(G.go[YOU].p) - y;

		x += (double)G.pv.x / G.pv.y * (d > 0 ? d : 0);
		t.to.y = G.go[YOU].p.y >> 16;
	} else
		x = 42 + (x - 42) * 3.5 / fmax(fabs(y - 90), 1);
	t.to.x = 256 * fmax(0, fmin(84, x + 3 * so_rand(p) - 1.5));
}
