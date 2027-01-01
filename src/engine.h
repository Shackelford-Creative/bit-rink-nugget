/* SPDX-License-Identifier: GPL-2.0-only */
/* engine.h: Bit Rink's rules. It knows nothing of screens, keys or sound.
 *
 * Call engine_start, then engine_step 60 times a second of game time with the
 * controls. Read G to draw; G.events says what just happened (for sound).
 * You are skater 0 and attack the top net; the CPU attacks the bottom one. In
 * 2-on-2, skater 1 is your teammate, and 2 and 3 are the CPU's. A side that
 * pulls its goalie gets an extra skater, who is always the last one.
 *
 * So far: 1-on-1 and 2-on-2, with goalies, passing, faceoffs, periods,
 * overtime and pulling the goalie; then the shootout (shootout.c). The rules come from Bit Rink's GameEngine.swift, CPUBrain.swift,
 * Teamwork.swift and Difficulty.swift.
 */
#ifndef ENGINE_H
#define ENGINE_H
#include "fixed.h"

/* the rink, in rink units (Rink.swift) */
#define R_LEFT		4
#define R_RIGHT		80
#define R_TOP		5
#define R_BOTTOM	99
#define R_CORNER	12
#define R_CX		42
#define R_CY		52
#define NET_L		35
#define NET_R		49
#define NET_DEPTH	5
#define LINE_TOP	14
#define LINE_BOT	90

enum { ROOKIE, PRO, LEGEND };
enum { YOU, CPU };		/* the two sides */
enum { PH_FACEOFF, PH_DRAW, PH_LIVE, PH_GOAL, PH_BREAK, PH_OVER,
	PH_READY, PH_ATTEMPT, PH_TRIED,
	PH_REPAIR };	/* (a shootout's: before a try, it, and how it went. Then new glass going in) */

#define NSKATERS	5	/* the most there are; G.n play */
#define PERIOD		3600	/* a minute, in steps */
#define OVERTIME	4	/* the period after the third */
#define SHOOTOUT	5	/* ... and after that */
#define ROUNDS		5	/* a shootout's, before sudden death */
#define PULL_WINDOW	1800	/* a goalie can be pulled in the third's last half minute */

enum {
	EV_WHISTLE = 1, EV_DROP = 2, EV_GOAL_YOU = 4, EV_GOAL_CPU = 8,
	EV_SHOT = 16, EV_SAVE = 32, EV_POST = 64, EV_BOARDS = 128, EV_HIT = 256,
	EV_CHECK = 512, EV_HORN = 1024, EV_FINAL = 2048, EV_DRAW_WON = 4096,
	EV_DRAW_LOST = 8192, EV_REBOUND = 16384, EV_PASS = 32768,
	EV_PULLED = 65536L,	/* a goalie's off to the bench */
	EV_SNAP = 131072L,	/* a stick broke */
	EV_STICK = 262144L,	/* ... and you've got a new one */
	EV_GLASS = 524288L,	/* a pane of glass broke */
	EV_OUT = 1048576L	/* the puck left the rink */
};

/* where a goalie is: in the net, skating to the bench, on it (with an extra
 * skater on instead), or skating back */
enum { IN_NET, TO_BENCH, ON_BENCH, TO_NET };

enum { OUT_OVER = 1, OUT_GAP };
#define REPAIR		SECS(7.5)	/* new glass: in place after FIXED */
#define FIXED		SECS(5.6)
enum { SO_GOAL, SO_SAVE, SO_MISS };

struct input {
	i8 dx, dy;		/* -1, 0, 1: the way you skate */
	u8 shoot;		/* the shoot key is down now */
	u8 pass, call;		/* the pass key, and the one that calls for it back */
	u8 pull;		/* the one that pulls your goalie */
};

struct skater {
	pos p;
	vec v;			/* vel */
	vec t;			/* where it's headed, fx */
	i16 top, acc;
	u8 side;
};

/* what a skater the computer runs has in mind (times count down, in steps) */
struct mind {
	i16 think;		/* till it decides where to go again */
	i16 idea;		/* ... and whether to shoot or pass */
	i16 aim;
	vec goal_t;		/* where it decided to go */
	i16 fumble;		/* just poked: it can't play the puck */
	i16 crash;		/* going to the net for a rebound */
	i16 bare;		/* its stick broke: till it has a new one */
	i16 dash;		/* ... and for a pass back, having just passed */
	i16 look;		/* till it looks for a pass out of trouble again */
	i16 open_wait;		/* till it looks for an open spot again */
	vec open_off;		/* the last one, from where it wanted to be */
};

struct goalie {
	pos p;
	vec v, t;
	i16 top, timer;
};

struct game {
	struct skater sk[NSKATERS];
	struct mind m[NSKATERS];
	u8 n, cpu;		/* how many skaters, and the CPU's first */
	u8 side;		/* how many a side, not counting an extra one */
	i8 extra;		/* the extra skater, or -1 */
	i8 next[NSKATERS];	/* the one after each on its side, or -1 */
	u8 net[2];		/* where each goalie is */
	u8 pulls[2], empty[2];	/* goalies pulled, and goals into an empty net */
	u8 into_empty;		/* the latest goal was one */
	i8 outlet;		/* who's getting open for a side with an extra skater */
	struct goalie go[2];	/* by side; only with goalies */
	pos pk;
	vec pv;
	u8 goalies, level, phase, period;
	i16 left;		/* steps left in this phase (not live, not draw) */
	i16 clock;		/* steps left in the period */
	u8 goals[2], shots[2], saves[2], draws, draws_won;
	u8 by[NSKATERS + 1], helped[NSKATERS + 1];	/* goals and assists: see box_line */
	i8 latest[2];		/* the last of each side to touch the puck: the one who scores */
	i8 feed[2];		/* who made each side's latest pass, or -1: an assist */
	u8 had_goalies;
	u32 now;		/* steps since the start */
	u32 events;		/* in the last step */
	u8 events_goal;		/* whose the latest goal was */
	i8 winner;		/* when over: YOU or CPU (-1 till then) */
	u32 seed;
	vec dot;		/* the faceoff dot, fx */

	/* the draw: -1 << 24 at the CPU's blade, 1 << 24 at yours */
	i32 tug;
	i16 drawt, you_on, cpu_on, sweep, pull, steady;
	i16 swing, swing_left, swing_wait;
	i8 sweep_by;

	/* the puck */
	u8 touch, control;	/* who touched it last; who last had control */
	i8 pass_to, held_by;
	i16 pass_left, held_left;
	u8 pass_feed;		/* (and not the puck won at a draw) */
	i8 timer_by;		/* who can shoot it straight off a pass */
	i16 timer_left;
	i8 shot_by;		/* the side of the latest shot, -1 for none */
	u8 shot_high;
	vec shot_from;
	i16 shot_age;
	i16 rebound_age;
	u8 rebound_off;
	i16 still, pinned;
	vec pinned_at;
	i16 save_gap, post_gap, board_gap, hit_gap, check_gap;

	/* you */
	i16 charge;		/* steps SHOOT has been held with the puck, 0 not */
	u8 charge_lost, blocked, cradled, was_down, was_pass, was_call, was_pull;
	i16 poke_wait;
	i16 call;		/* you've called for the puck, and for how long */

	/* your teammate */
	i16 waiting;		/* holding your call's pass back for a clear lane */

	/* broken sticks and glass, and the puck out of the rink */
	pos bits;		/* the latest broken stick, on the ice ... */
	i16 bits_left;		/* ... for this long */
	u8 pane;		/* a broken pane: 0 none, 1 the top end's left one, 2 its right, 3 and 4 the bottom's */
	i16 crew;		/* how long the crew's been at it */
	i16 lift;		/* the puck's up off the ice, for this long */
	u8 out;			/* it's just gone: OUT_OVER the glass, or OUT_GAP where a pane was */

	/* the shootout */
	u8 so;			/* 0 none, 1 by itself, 2 after a tied game */
	u8 so_you;		/* you're shooting (or in goal) */
	u8 so_shot, so_saved, so_five, so_held;	/* it's off; off the goalie; between the pads; an arrow was down */
	u8 so_out;		/* how the latest try went */
	u8 so_taken[2], so_goals[2];
	u32 so_marks[2];	/* each try, 1 a goal, the latest the lowest bit */
	i16 so_time;		/* steps since the try began, or the shot */
	i16 so_lane, so_cut, so_cut_at, so_from;	/* what the CPU's shooter has in mind, fx */
};

extern struct game G;

/* side: skaters a side, 1 or 2, or 0 for just a shootout */
void engine_start(int level, int side, u32 seed);
void engine_step(const struct input *in);

/* close enough to play the puck with a shot */
int has_puck(int i);
int sees_net(int i);
/* how far your shot is wound up, 0 .. 256 */
int charge_level(void);
/* you can pull your goalie now */
int can_pull(void);

/* the box score. Where skater i's goals and assists are kept: its own number,
 * but for an extra one, whose side's is NSKATERS - 1 (yours) or NSKATERS */
int box_line(int i);
int save_rate(int side);	/* in thousandths, or -1: no goalie, or no shots */
int draw_rate(int side);	/* faceoffs won, in hundredths, or -1 */

/* for the tests */
struct so_test { vec to; i8 way; u8 shoot; };
extern const struct so_test *shootout_test;
i16 shootout_gap(void);
i16 board_distance(i16 x, i16 y);
i16 hit_boards(pos *p, vec *v, i16 r, i16 bounce);
i16 hit_net(int top, pos *p, vec *v, i16 r, int open, i16 bounce);
i16 hit_posts(int top, pos *p, vec *v, i16 r);

#endif
