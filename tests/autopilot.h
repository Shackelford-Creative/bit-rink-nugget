/* autopilot.h: plays your side the way Bit Rink's own test player does
 * (Autopilot.swift), so the two engines' scores can be compared. */
#include <math.h>
#include <string.h>
#include "../src/engine.h"

struct auto_state { u32 dice; double next, gap; int t, was; };

static double ap_rand(struct auto_state *a) { return rnd(&a->dice) / 65536.0; }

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
