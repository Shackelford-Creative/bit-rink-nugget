/* SPDX-License-Identifier: GPL-2.0-only */
/* screens.c: the menu, the box score and the speed test's results */
#include "engine.h"
#include "paint.h"
#include "game.h"
#include "version.h"

/* as large as the title's box has room for, and no larger than Bit Rink's */
#define TITLE_FITS	(300 / (6 * ((int)sizeof(GAME_TITLE) - 1)))
#define TITLE_SIZE	(TITLE_FITS > 5 ? 5 : TITLE_FITS)

const struct team teams[TEAMS] = { GAME_TEAMS };
/* by G.side and G.level, and the same for what's picked */
const char *const game_name[] = { "SHOOTOUT", "1 ON 1", "2 ON 2" };
const char *const level_name[] = { "ROOKIE", "PRO", "LEGEND" };

/* what the menu starts with, the first time. (Bit Rink starts on 2 on 2, and with these two teams, as well) */
struct picks pick = { ROW_YOU, 2, ROOKIE, { 1, 2 }, 0 };
unsigned short record[4][3];		/* (draw.h says of what) */

/* words that end at x */
static void ends(u8 *p, int x, int y, const char *s, int size)
{
	const char *q;

	for (q = s; *q; q++)
		x -= 6 * size;
	text(p, x + size, y, s, size, 0);
}

/* what is in bg, onto both pages */
static void both(void)
{
	draw_page(0);
	draw_page(1);
}

/* ---- the menu ---- */

/* the top of each row of choices */
static const i16 row_y[ROWS_N] = { 102, 150, 200, 232 };

/* one row of the menu onto p, and the > beside the row the arrows change: a team with its crest, or
 * three boxes with the picked one filled */
static void choices(u8 *p, int row)
{
	const int y = row_y[row];
	int i;

	for (i = 0; i < ROWS_N; i++) {	/* (which row it is) */
		const int at = row_y[i] + (i < ROW_GAME ? 18 : 9);

		rect(p, 103, at, 109, at + 8, 1);
		if (i == pick.row)
			text(p, 103, at, ">", 1, 0);
	}
	if (row < ROW_GAME) {
		const int on = row == pick.row, t = pick.team[row];

		frame(p, 112, y, 400, y + 44, !on, 0);
		text(p, 120, y + 5, row ? "CPU" : "YOU", 1, on);
		text(p, 124, y + 22, "<", 2, on);
		text(p, 384, y + 22, ">", 2, on);
		crest(p, 150, y + 6, t, 2, 0);
		text(p, 196, y + 15, teams[t].name, 2, on);
		return;
	}
	for (i = 0; i < 3; i++) {
		static const i16 left[2][3] = { { 290, 112, 201 }, { 112, 210, 308 } };
		static const i16 right[2][3] = { { 400, 196, 285 }, { 204, 302, 400 } };
		const int k = row == ROW_LEVEL, x0 = left[k][i], x1 = right[k][i], on = i == (k ? pick.level : pick.side);

		frame(p, x0, y, x1, y + 26, !on, 0);
		centered(p, (x0 + x1) >> 1, y + 6, k ? level_name[i] : game_name[i], 2, on);
	}
}

/* (straight onto the pages: bg is only for when the menu opens) */
void draw_choices(int row)
{
	choices(plat_page(0), row);
	choices(plat_page(1), row);
}

/* whether the sound is on, onto p */
static void sound_line(u8 *p)
{
	rect(p, 200, 290, 312, 298, 1);
	centered(p, 256, 290, pick.quiet ? "M: SOUND OFF" : "M: SOUND ON", 1, 0);
}

void draw_sound(void)
{
	sound_line(plat_page(0));
	sound_line(plat_page(1));
}

/* the whole menu */
void draw_menu(int box)
{
	int i;

	crowd(bg);
	frame(bg, 96, 14, 416, 85, 1, 0);
	frame(bg, 99, 17, 413, 82, 1, 0);
	centered(bg, 256, 24 + (5 - TITLE_SIZE) * 7 / 2, GAME_TITLE, TITLE_SIZE, 0);
	centered(bg, 256, 68, GAME_LINE, 1, 0);
	frame(bg, 96, 92, 416, 331, 1, 0);
	frame(bg, 99, 95, 413, 328, 1, 0);
	for (i = 0; i < ROWS_N; i++)
		choices(bg, i);
	centered(bg, 256, 264, "UP AND DOWN: ROW   LEFT AND RIGHT: CHANGE", 1, 0);
	centered(bg, 256, 277, "SPACE TO PLAY", 1, 0);
	sound_line(bg);
	centered(bg, 256, 303, box ? "B: BOX SCORE   T: SPEED TEST   Q: QUIT" : "T: SPEED TEST   Q: QUIT", 1, 0);
	centered(bg, 256, 316, "V" VERSION, 1, 0);
	both();
}

/* ---- the box score ---- */

/* a whole number of up to 5 figures, ending at x */
static void ends_n(int x, int y, int n)
{
	char s[6], *q = s + 5;

	*q = 0;
	do
		*--q = '0' + n % 10;
	while ((n /= 10));
	ends(bg, x, y, q, 1);
}

/* a percentage ending at x, or with saves a save percentage as hockey writes it (.912). A dash for
 * none */
static void ends_rate(int x, int y, int n, int saves)
{
	char s[6];

	if (n < 0)
		ends(bg, x, y, "-", 1);
	else if (!saves) {
		number(s, n % 100);
		if (n == 100)
			s[0] = '1', s[1] = s[2] = '0', s[3] = 0;
		for (n = 0; s[n]; n++)
			;
		s[n] = '%', s[n + 1] = 0;
		ends(bg, x, y, s, 1);
	} else if (n == 1000)
		ends(bg, x, y, "1.000", 1);
	else {
		s[0] = '.', s[1] = '0' + n / 100, s[2] = '0' + n / 10 % 10, s[3] = '0' + n % 10, s[4] = 0;
		ends(bg, x, y, s, 1);
	}
}

/* words and numbers, one after the other, into s: each returns where the next one goes */
static char *add(char *s, const char *t)
{
	while ((*s = *t++))
		s++;
	return s;
}

static char *add_n(char *s, int n)
{
	if (n > 99) {
		s = add_n(s, n / 100);
		*s++ = '0' + n / 10 % 10, *s++ = '0' + n % 10, *s = 0;
		return s;
	}
	number(s, n);
	return s + (n > 9 ? 2 : 1);
}

/* one skater's goals, assists and points. i is as box_line has it */
static void skater_line(int i, int y)
{
	static const char *const name[2][2][2] = { { { "YOU", "TEAMMATE" }, { "CENTER", "WING" } }, { { "EXTRA", "EXTRA" }, { "EXTRA", "EXTRA" } } };
	const int extra = i >= NSKATERS - 1, side = extra ? i - (NSKATERS - 1) : i >= G.side;

	crest(bg, 76, y - 1, pick.team[side], 1, 1);
	text(bg, 92, y, name[extra][side][extra ? 0 : i - side * G.side], 1, 0);
	ends_n(320, y, G.by[i]);
	ends_n(360, y, G.helped[i]);
	ends_n(400, y, G.by[i] + G.helped[i]);
}

/* the two tables: each side's numbers, and each skater's */
static void tables(void)
{
	static const struct { i16 x; const char *s; } heads[] = {
		{ 220, "G" }, { 270, "SOG" }, { 325, "SV%" }, { 370, "FO" }, { 425, "FO%" },
	}, points[] = { { 320, "G" }, { 360, "A" }, { 400, "P" } };
	/* (your side's, then the CPU's; an extra skater's only with a point) */
	static const u8 order[2][6] = { { 0, NSKATERS - 1, 1, NSKATERS, 255 }, { 0, 1, NSKATERS - 1, 2, 3, NSKATERS } };
	int i, y = 206;

	rect(bg, 72, 135, 440, 136, 0);
	rect(bg, 72, 186, 440, 187, 0);
	for (i = 0; i < 5; i++)
		ends(bg, heads[i].x, 140, heads[i].s, 1);
	for (i = 0; i < 2; i++) {
		const int at = 154 + i * 16;

		crest(bg, 76, at - 1, pick.team[i], 1, 1);
		text(bg, 92, at, teams[pick.team[i]].code, 1, 0);
		ends_n(220, at, G.goals[i]);
		ends_n(270, at, G.shots[i]);
		ends_rate(325, at, save_rate(i), 1);
		ends_n(370, at, i ? G.draws - G.draws_won : G.draws_won);
		ends_rate(425, at, draw_rate(i), 0);
	}
	text(bg, 76, 193, "SKATER", 1, 0);
	for (i = 0; i < 3; i++)
		ends(bg, points[i].x, 193, points[i].s, 1);
	for (i = 0; i < 6; i++) {
		const int k = order[G.side - 1][i];

		if (k == 255)
			break;
		if (k >= NSKATERS - 1 && !(G.by[k] + G.helped[k]))
			continue;
		skater_line(k, y);
		y += 12;
	}
}

/* the box score of the game in G. It's drawn in bg, as every screen is, and then shown */
void draw_box(int over)
{
	const int alone = G.so == 1;	/* (just a shootout: no skaters to count) */
	const unsigned short *r = record[alone ? 3 : G.level];
	char s[64], *q;
	int i;

	if (over) {
		/* (the last picture of the game, behind it) */
		const u32 *from = (const u32 *)plat_page(!plat_back());
		u32 *to = (u32 *)bg;

		for (i = 0; i < STRIDE * SH / 4; i++)
			*to++ = *from++;
	} else
		crowd(bg);
	frame(bg, 60, 26, 452, 317, 1, 0);
	frame(bg, 63, 29, 449, 314, 1, 0);
	centered(bg, 256, 38, G.winner == YOU ? "YOU WIN!" : "CPU WINS", 3, 0);
	q = add(s, alone ? "SHOOTOUT" : "FINAL");
	if (G.so == 2) {
		q = add_n(add(q, " IN A SHOOTOUT, "), G.so_goals[YOU]);
		q = add_n(add(q, "-"), G.so_goals[CPU]);
	} else if (!alone && G.period == OVERTIME)
		q = add(q, " IN OVERTIME");
	add(add(q, " - "), level_name[G.level]);
	centered(bg, 256, 66, s, 1, 0);
	for (i = 0; i < 2; i++) {
		const int t = pick.team[i];

		crest(bg, i ? 360 : 120, 82, t, 2, 0);
		number(s, G.goals[i]);
		if (i) {
			ends(bg, 352, 91, s, 2);
			ends(bg, 393, 120, teams[t].name, 1);
		} else {
			text(bg, 160, 91, s, 2, 0);
			text(bg, 120, 120, teams[t].name, 1, 0);
		}
	}
	centered(bg, 256, 91, "-", 2, 0);
	if (!alone)
		tables();
	/* (RECORD ON PRO: 12 WINS, 7 LOSSES, 2 IN OVERTIME) */
	q = alone ? add(s, "SHOOTOUT RECORD: ") : add(add(add(s, "RECORD ON "), level_name[G.level]), ": ");
	q = add(add_n(q, r[0]), r[0] == 1 ? " WIN, " : " WINS, ");
	q = add(add_n(q, r[1]), r[1] == 1 ? " LOSS" : " LOSSES");
	if (r[2])
		add(add_n(add(q, ", "), r[2]), " IN OVERTIME");
	centered(bg, 256, 283, s, 1, 0);
	centered(bg, 256, 299, over ? "SPACE: PLAY AGAIN    M: MENU" : "SPACE: BACK TO THE MENU", 1, 0);
	both();
}

/* ---- the speed test ---- */

/* (for a photo from someone with the real machine) */
static void speed_line(int y, const char *game, int tenths)
{
	char s[40];

	add_n(add(add_n(add(s, game), tenths / 10), "."), tenths % 10);
	centered(bg, 256, y, s, 2, 0);
}

/* the speed test's results */
void draw_speed(int two, int one)
{
	crowd(bg);
	frame(bg, 96, 60, 416, 270, 1, 0);
	frame(bg, 99, 63, 413, 267, 1, 0);
	centered(bg, 256, 80, "SPEED TEST", 3, 0);
	speed_line(122, "2 ON 2: ", two);
	speed_line(146, "1 ON 1: ", one);
	centered(bg, 256, 172, "PICTURES A SECOND. THE GOAL IS 30", 1, 0);
	centered(bg, 256, 200, "ON A REAL MAC? SEND US A PHOTO:", 1, 0);
	centered(bg, 256, 214, GAME_HOME, 1, 0);
	centered(bg, 256, 244, "SPACE: BACK TO THE MENU    V" VERSION, 1, 0);
	both();
}
