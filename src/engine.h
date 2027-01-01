/* SPDX-License-Identifier: GPL-2.0-only */
/* engine.h: Bit Rink's rules. It knows nothing of screens, keys or sound.
 *
 * Call engine_start, then engine_step 60 times a second of game time with the
 * controls. Read G to draw; G.events says what just happened (for sound).
 * You are skater 0 and attack the top net; the CPU attacks the bottom one. In
 * 2-on-2, skater 1 is your teammate, and 2 and 3 are the CPU's. A side that
 * pulls its goalie gets an extra skater, who is always the last one.
 *
 * It has 1-on-1 and 2-on-2, with goalies, passing, faceoffs, periods, overtime
 * and pulling the goalie, and the shootout (shootout.c). The rules come from Bit
 * Rink's GameEngine.swift, CPUBrain.swift, Teamwork.swift and Difficulty.swift.
 */
#ifndef ENGINE_H
#define ENGINE_H
#include "fixed.h"

/* the rink, in rink units (Rink.swift): 84 across and 104 up and down, y going down. The boards, */
/* the corners' radius, the middle; then the nets, which open onto the two goal lines */
#define R_LEFT		4
#define R_RIGHT		80
#define R_TOP		5
#define R_BOTTOM	99
#define R_CORNER	12
#define R_CX		42
#define R_CY		52
#define NET_L		35	/* the posts */
#define NET_R		49
#define NET_DEPTH	5
#define LINE_TOP	14	/* the goal line you shoot at */
#define LINE_BOT	90	/* ... and yours */

enum { ROOKIE, PRO, LEGEND };
enum { YOU, CPU };		/* the two sides */
/* what's going on (G.phase): lining up, the draw, play, a goal's celebration, between periods, over */
enum { PH_FACEOFF, PH_DRAW, PH_LIVE, PH_GOAL, PH_BREAK, PH_OVER,
	PH_READY, PH_ATTEMPT, PH_TRIED,
	PH_REPAIR };	/* (a shootout's: before a try, it, and how it went. Then new glass going in) */

#define NSKATERS	5	/* the most there are; G.n play */
#define PERIOD		3600	/* a minute, in steps */
#define OVERTIME	4	/* the period after the third */
#define SHOOTOUT	5	/* ... and after that */
#define ROUNDS		5	/* a shootout's, before sudden death */
#define PULL_WINDOW	1800	/* a goalie can be pulled in the third's last half minute */

/* what just happened: bits of G.events, for the one step it happened in */
enum {
	EV_WHISTLE = 1,		/* play stopped */
	EV_DROP = 2,		/* the puck's dropped for a draw */
	EV_GOAL_YOU = 4, EV_GOAL_CPU = 8,
	EV_SHOT = 16, EV_SAVE = 32,
	EV_POST = 64, EV_BOARDS = 128,	/* the puck hit one */
	EV_HIT = 256,		/* ... or a stick */
	EV_CHECK = 512,		/* two skaters ran into each other, hard */
	EV_HORN = 1024,		/* a period's over */
	EV_FINAL = 2048,	/* ... and so is the game */
	EV_DRAW_WON = 4096, EV_DRAW_LOST = 8192,
	EV_REBOUND = 16384,	/* a goalie kicked one out */
	EV_PASS = 32768,
	EV_PULLED = 65536L,	/* a goalie's off to the bench */
	EV_SNAP = 131072L,	/* a stick broke */
	EV_STICK = 262144L,	/* ... and you've got a new one */
	EV_GLASS = 524288L,	/* a pane of glass broke */
	EV_OUT = 1048576L	/* the puck left the rink */
};

/* where a goalie is: in the net, skating to the bench, on it (with an extra
 * skater on instead), or skating back */
enum { IN_NET, TO_BENCH, ON_BENCH, TO_NET };

enum { OUT_OVER = 1, OUT_GAP };	/* how the puck left the rink (G.out) */
#define REPAIR		SECS(7.5)	/* new glass: in place after FIXED */
#define FIXED		SECS(5.6)
enum { SO_GOAL, SO_SAVE, SO_MISS };	/* how a shootout try went (G.so_out) */

/* what you're doing, each step */

struct input {
	i8 dx, dy;		/* -1, 0, 1: the way you skate */
	u8 shoot;		/* the shoot key is down now */
	u8 pass, call;		/* the pass key, and the one that calls for it back */
	u8 pull;		/* the one that pulls your goalie */
};

/* anyone who skates, you included */
struct skater {
	pos p;
	vec v;			/* vel */
	vec t;			/* where it's headed, fx */
	i16 top, acc;		/* top speed, and the most it changes in a step */
	u8 side;		/* YOU or CPU */
};

/* what a skater the computer runs has in mind (times count down, in steps) */
struct mind {
	i16 think;		/* till it decides where to go again */
	i16 idea;		/* ... and whether to shoot or pass */
	i16 aim;		/* where in the net it means to shoot: fx from the middle */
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
	vec v, t;		/* as a skater's */
	i16 top, timer;		/* its speed for now, and steps till it looks again */
};

/* the whole game. Only the rules change it; anyone may read it. YOU and CPU index the pairs */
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
	i8 wears_67;		/* the skater with number 67 on, or -1 (main.c says, after engine_start) */
	u8 six_seven;		/* the latest goal was 67's, and made it 6 to 7 */
	i8 outlet;		/* who's getting open for a side with an extra skater */
	struct goalie go[2];	/* by side; only with goalies */
	pos pk;			/* the puck, and its speed (vel) */
	vec pv;
	u8 goalies;		/* there are some */
	u8 level, phase;	/* ROOKIE.., PH_.. */
	u8 period;		/* 1 to 3, OVERTIME or SHOOTOUT */
	i16 left;		/* steps left in this phase (not live, not draw) */
	i16 clock;		/* steps left in the period */
	u8 goals[2], shots[2], saves[2];
	u8 draws, draws_won;	/* faceoffs, and how many you won */
	u8 by[NSKATERS + 1], helped[NSKATERS + 1];	/* goals and assists: see box_line */
	i8 latest[2];		/* the last of each side to touch the puck: the one who scores */
	i8 feed[2];		/* who made each side's latest pass, or -1: an assist */
	u8 had_goalies;		/* there were some before the shootout, for the box score */
	u32 now;		/* steps since the start */
	u32 events;		/* in the last step */
	u8 events_goal;		/* whose the latest goal was */
	i8 winner;		/* when over: YOU or CPU (-1 till then) */
	u32 seed;		/* the dice (rnd): the same seed and keys, the same game */
	vec dot;		/* the faceoff dot, fx */

	/* the draw: -1 << 24 at the CPU's blade, 1 << 24 at yours */
	i32 tug;
	i16 drawt;		/* steps since the puck dropped */
	i16 you_on, cpu_on;	/* when each gets a stick on it (-1: you haven't yet) */
	i16 sweep;		/* won: steps left of the winner sweeping it back */
	i16 pull;		/* how fast you've been tapping; it fades */
	i16 steady;		/* how hard the CPU pulls */
	i16 swing, swing_left, swing_wait;	/* ... its burst or lapse: how much, how long, till the next */
	i8 sweep_by;		/* who won */

	/* the puck */
	u8 touch, control;	/* who touched it last; who last had control */
	i8 pass_to;		/* the skater a pass is going to, or -1, ... */
	i8 held_by;		/* the goalie with it in the glove, or -1, ... */
	i16 pass_left, held_left;	/* ... and for how much longer */
	u8 pass_feed;		/* it's a real pass (and not the puck won at a draw) */
	i8 timer_by;		/* who can shoot it straight off a pass */
	i16 timer_left;		/* ... and for how much longer */
	i8 shot_by;		/* the side of the latest shot, -1 for none */
	u8 shot_high;		/* it's rising: the glove's, or over the glass */
	vec shot_from;		/* where it was taken, fx */
	i16 shot_age;		/* steps since */
	i16 rebound_age;	/* steps since a goalie kicked one out, */
	u8 rebound_off;		/* and which one did */
	i16 still, pinned;	/* how long it's been stopped, or stuck along the boards ... */
	vec pinned_at;		/* ... about here */
	i16 save_gap, post_gap, board_gap, hit_gap, check_gap;	/* till the same event can be told again */

	/* you */
	i16 charge;		/* steps SHOOT has been held with the puck, 0 not */
	u8 charge_lost;		/* steps without the puck while winding up */
	u8 blocked;		/* a goalie got in the way of the puck on your blade */
	u8 cradled;		/* the puck's riding your blade */
	u8 was_down, was_pass, was_call, was_pull;	/* the keys a step ago, to tell a press from a hold */
	i16 poke_wait;		/* till you can poke again */
	i16 call;		/* you've called for the puck, and for how long */

	/* your teammate */
	i16 waiting;		/* holding your call's pass back for a clear lane */

	/* broken sticks and glass, and the puck out of the rink */
	pos bits;		/* the latest broken stick, on the ice ... */
	i16 bits_left;		/* ... for this long */
	u8 pane;		/* a broken pane: 0 none, 1 the top end's left one, 2 its right, 3 and 4 the bottom's */
	i16 crew;		/* how long the crew that fixes it has been at it */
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

extern struct game G;		/* the one there is */

/* side: skaters a side, 1 or 2, or 0 for just a shootout */
void engine_start(int level, int side, u32 seed);
void engine_step(const struct input *in);

/* close enough to play the puck with a shot; and nothing in the way of putting it on net */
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

/* for the tests: a player for the shootout (where to skate; as a goalie, which
 * way to dive; and shooting), the room between the CPU's goalie's pads, and
 * then the shapes: how far outside the boards a place is, and a circle of
 * radius r against the boards, a net and its posts. Those three move it out,
 * bounce it, and say how hard it hit (vel, 0 for not at all). top: that net */
struct so_test { vec to; i8 way; u8 shoot; };
extern const struct so_test *shootout_test;
i16 shootout_gap(void);
i16 board_distance(i16 x, i16 y);
i16 hit_boards(pos *p, vec *v, i16 r, i16 bounce);
i16 hit_net(int top, pos *p, vec *v, i16 r, int open, i16 bounce);
i16 hit_posts(int top, pos *p, vec *v, i16 r);

#endif
