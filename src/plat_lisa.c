/* SPDX-License-Identifier: GPL-2.0-only */
/* plat_lisa.c: the Apple Lisa, on Nugget Linux's desktop
 *
 * A window, drawn straight onto the screen for as long as it's in front. The
 * Lisa has one page, no count of the screen's blanks, and no sound here. What
 * it has instead of a Mac's keyboard events: the console can say which Shift,
 * Option and Command keys are held, eight of them, so for as long as a game's
 * in play the keys to hold down are made eight of those (hold_keys). Otherwise
 * the keys are typed, as in any window.
 */
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <linux/input-event-codes.h>
#include <linux/kd.h>
#include "nugapp.h"
#include "plat.h"
#include "game.h"
#include "version.h"
#include "nugget.h"

/* (linux/keyboard.h's, which has other K_s than plat.h's) */
#define HELD_KEY(n)	(7 << 8 | (n))	/* KT_SHIFT: one of the eight to hold */
#define CALL_KEY(n)	(15 << 8 | (n))	/* KT_CSI: ESC [ n ~ */
#define NO_TABLE	0x27f			/* K_NOSUCHMAP */
#define ALL_TABLES	256

#define AT_X	96			/* where the window goes: at a multiple of 16, as the drawing */
#define AT_Y	88			/* ... is two bytes at a time from an even one */
#define LEAST	16			/* KB to leave free: with less, Nugget stops programs */

static unsigned char *screen;		/* the window's first byte on it */
static int closed, lost;		/* the desktop has closed it; something was over it */
static int playing;			/* the keys are for holding down */
static unsigned taps[8], ntaps;		/* K_ keys typed, still to be told */
static unsigned tapped;			/* K_ keys held since plat_keys last looked */

/* ---- the clock ---- */

/* 60 a second, from the time of day */
unsigned long plat_ticks(void)
{
	static long first;
	struct timeval t;

	gettimeofday(&t, 0);
	if (!first)
		first = t.tv_sec;
	return ((unsigned long)(t.tv_sec - first) * 60 + (unsigned long)t.tv_usec * 3 / 50000) & 0x7fffffff;
}

/* ---- the memory and the pictures ---- */

/* KB of memory free, as Nugget counts it; or plenty, if it doesn't say */
int plat_free(void)
{
	char b[256], *p;
	int fd = open("/proc/meminfo", O_RDONLY), n = -1;

	if (fd >= 0) {
		n = read(fd, b, sizeof b - 1);
		close(fd);
	}
	b[n > 0 ? n : 0] = 0;
	p = strstr(b, "MemAvailable:");
	return p ? atoi(p + 13) : 9999;
}

/* (all of it's asked for before the menu shows: a game that runs out later is stopped without a word) */
void *plat_mem(unsigned long n)
{
	void *p = malloc(n);

	if (p && plat_free() < LEAST)
		free(p), p = 0;
	return p;
}

/* The pictures are a file beside the game in the Games folder, ART_LISA there. (The program can't read its
 * own, as the Mac's does: Nugget uses it up as it starts.) They have terms of their own: NAME-AND-LOOK.md */
#define ART_AT		"@0:Games:" GAME " Art"
#define ART_TMP		"/tmp/.bitrink-art"		/* in memory, to read it from */
#define ART_MOST	8192
static unsigned char *art;
static unsigned long art_size;

static void read_art(void)
{
	int fd;
	long n;

	unlink(ART_TMP);
	if (nug_disk("c\t" ART_AT "\t" ART_TMP, 0, 0) < 0)
		return;
	fd = open(ART_TMP, O_RDONLY);
	if (fd >= 0) {
		n = lseek(fd, 0, SEEK_END);
		if (n > 0 && n <= ART_MOST && lseek(fd, 0, SEEK_SET) == 0 && (art = malloc(n))) {
			if (read(fd, art, n) == n)
				art_size = n;
			else
				free(art), art = 0;
		}
		close(fd);
	}
	unlink(ART_TMP);
}

const unsigned char *plat_art(unsigned long *n) { *n = art_size; return art; }

/* ---- the keys to hold ---- */

/* Which of the console's eight each is. The first four are also Shift, the right Option, Command and the
 * left Option, which then do the same: nothing a game can't bear */
static const struct { unsigned char code, bit; } holds[] = {
	{ KEY_G, 0 }, { KEY_X, 1 }, { KEY_TAB, 1 }, { KEY_C, 2 }, { KEY_SPACE, 3 },
	{ KEY_W, 4 }, { KEY_A, 5 }, { KEY_S, 6 }, { KEY_D, 7 },
	/* (the keypad's arrows are these four keys on a Lisa) */
	{ KEY_KPSLASH, 4 }, { KEY_KPPLUS, 5 }, { KEY_COMMA, 6 }, { KEY_KPASTERISK, 7 },
};
static const unsigned short held_k[8] = { K_PULL, K_PASS, K_CALL, K_SHOOT, K_UP, K_LEFT, K_DOWN, K_RIGHT };
/* These are typed, but while any of those is held only the function keys' kind of key is heard: so they
 * send one of those, ESC [ number ~ */
static const struct { unsigned char code, number; } calls[] = { { KEY_P, 41 }, { KEY_Q, 42 } };

#define NHOLDS	(int)(sizeof holds / sizeof holds[0])
#define NCALLS	(int)(sizeof calls / sizeof calls[0])
#define TABLES	12			/* the console has one for each mix of Shift, Option and so on it
					 * uses: 7 */
static int tty = -1;
static unsigned char table[TABLES];	/* which those are */
static int ntables;
static unsigned short was_key[TABLES][NHOLDS + NCALLS];	/* what the keys did before */
static volatile sig_atomic_t taken;

/* what a key does in a table, or 0 */
static unsigned key_in(int t, int code)
{
	struct kbentry e = { t, code, 0 };

	return ioctl(tty, KDGKBENT, &e) ? 0 : e.kb_value;
}

static void set_key(int t, int code, unsigned to)
{
	struct kbentry e = { t, code, to };

	ioctl(tty, KDSKBENT, &e);
}

/* the tables there are, and the keys as they are in them. 0 if the console can't be had */
static int find_tables(void)
{
	int t, i;

	tty = open("/dev/tty0", O_RDWR | O_NOCTTY);
	if (tty < 0)
		return 0;
	/* (setting a key in one that isn't there would make it, which takes memory) */
	for (t = ntables = 0; t < ALL_TABLES && ntables < TABLES; t++) {
		const unsigned first = key_in(t, 0);

		if (first && first != NO_TABLE)
			table[ntables++] = t;
	}
	for (t = 0; t < ntables; t++)
		for (i = 0; i < NHOLDS + NCALLS; i++)
			was_key[t][i] = key_in(table[t], i < NHOLDS ? holds[i].code : calls[i - NHOLDS].code);
	return ntables > 0;
}

/* The game's keys made keys to hold (1), or all as they were (0). The plain table, which is the first, says
 * what's held, and the others what a letter is with that: so it goes last when they're made, and first when
 * they go back. (Otherwise there's a moment when Space is Option and W still W: Option-W closes the window) */
static void hold_keys(int on)
{
	int k, t, i;

	if (on == taken)
		return;
	if (on)
		taken = 1;	/* (first: if it's stopped halfway they still go back) */
	for (k = 0; k < ntables; k++)
		for (t = on ? ntables - 1 - k : k, i = 0; i < NHOLDS + NCALLS; i++)
			if (i < NHOLDS)
				set_key(table[t], holds[i].code, on ? HELD_KEY(holds[i].bit) : was_key[t][i]);
			else
				set_key(table[t], calls[i - NHOLDS].code, on ? CALL_KEY(calls[i - NHOLDS].number) : was_key[t][i]);
	taken = on;
}

/* told to stop: the keyboard's everyone's */
static void stopped(int sig)
{
	(void)sig;
	hold_keys(0);
	_exit(1);
}

/* K_ bits of what's held now */
static unsigned held(void)
{
	unsigned m = nug_mods(), k = 0;
	int i;

	for (i = 0; i < 8; i++)
		if (m >> i & 1)
			k |= held_k[i];
	return k;
}

/* ---- the keys typed ---- */

static void tap(unsigned k)
{
	if (k && ntaps < sizeof taps / sizeof taps[0])
		taps[ntaps++] = k;
}

/* one byte of what the keyboard sends: a letter, or a part of ESC [ A, or of ESC [ 41 ; 5 ~ */
static void typed(unsigned char c)
{
	static const struct { char c; unsigned short k; } does[] = {
		{ 'w', K_UP }, { 's', K_DOWN }, { 'a', K_LEFT }, { 'd', K_RIGHT }, { ' ', K_SHOOT }, { 'x', K_PASS },
		{ '\t', K_PASS }, { 'c', K_CALL }, { 'p', K_PAUSE }, { 'q', K_QUIT }, { 'Q' - '@', K_QUIT }, { 'g', K_PULL },
		{ 't', K_TEST }, { 'b', K_BOX }, { 'm', K_MENU }, { '\r', K_OK }, { '\n', K_OK },
	};
	static const unsigned short arrows[4] = { K_UP, K_DOWN, K_RIGHT, K_LEFT };
	static int state, n, whole;
	unsigned i;

	if (c == 27) {
		state = 1;
		return;
	}
	if (state == 1) {
		state = c == '[' ? 2 : 0;
		n = whole = 0;
		if (state)
			return;
	}
	if (state == 2) {
		if (c >= '0' && c <= '9') {
			if (!whole && n < 1000)
				n = n * 10 + c - '0';
			return;
		}
		if (c == ';') {			/* (then, what else was held) */
			whole = 1;
			return;
		}
		state = 0;
		if (c >= 'A' && c <= 'D')
			tap(arrows[c - 'A']);
		else if (c == '~')
			tap(n == calls[0].number ? K_PAUSE : n == calls[1].number ? K_QUIT : 0);
		return;
	}
	if (c >= 'A' && c <= 'Z')
		c += 'a' - 'A';
	for (i = 0; i < sizeof does / sizeof does[0]; i++)
		if (does[i].c == (char)c)
			tap(does[i].k);
}

/* one of the desktop's events */
static void heard(const struct nug_event *e)
{
	int i;

	if (e->type == NUG_CLOSED)
		closed = 1;
	else if (e->type == NUG_DOWN && playing)
		tap(K_PAUSE);			/* (a click: as Nugget's own games have it) */
	else if (e->type == NUG_EXPOSE)
		lost = 1;
	else if (e->type == NUG_KEY) {
		if (e->n == 1 && e->key[0] == 27)
			tap(K_QUIT);		/* (the key by itself) */
		else
			for (i = 0; i < e->n; i++)
				typed(e->key[i]);
	}
}

/* ---- the window ---- */

/* it's in front, and ours to draw on: then screen is where it is */
static int in_front(void)
{
	int stride = 0;
	unsigned char *s = nug_screen_at(win, 0, 0, SW, SH, &stride);

	if (!s || (unsigned long)s & 1 || stride != STRIDE)
		return 0;
	screen = s;
	return 1;
}

/* till it is, or it's closed, or tries have been made. The keys are everyone's meanwhile */
static void wait_front(int tries)
{
	struct nug_event e;

	hold_keys(0);
	while (!closed && !in_front() && tries) {
		const int n = nug_event(&e, 500);

		if (tries > 0)
			tries--;
		if (n < 0)
			closed = 1;
		else if (n > 0)
			heard(&e);
		if (nug_direct(win) && nug_screen_x(win) & 15)
			nug_place(win, AT_X, AT_Y);	/* (moved to where the drawing can't be) */
	}
	lost = 1, ntaps = 0;
}

/* plat_open's way out: everything back, and the reason */
static int refuse(const char *why)
{
	plat_close();
	plat_sorry(why);
	return 0;
}

int plat_open(const char *self)
{
	(void)self;
	if (nug_init() < 0)
		return 0;
	nug_about(GAME " " VERSION "\nA retro hockey game. W A S D or the keypad skate, Space shoots, X passes, G pulls the goalie, P pauses, Q quits.");
	win = nug_window_at(SW, SH, NUG_REDRAWS | NUG_DIRECT | NUG_NOPOINTER, GAME, AT_X, AT_Y);
	if (win < 0)
		return 0;
	read_art();
	if (!art)
		return refuse("\"" GAME " Art\" must be with it in Games.");
	if (!find_tables())
		return refuse("It can't read the keyboard.");
	signal(SIGTERM, stopped), signal(SIGHUP, stopped), signal(SIGINT, stopped);
	wait_front(20);
	if (closed)
		return 0;
	if (!in_front())
		return refuse("It can't draw on this screen.");
	lost = 0;
	return 1;
}

void plat_close(void)
{
	hold_keys(0);
	if (tty >= 0)
		close(tty);
	tty = -1;
}

unsigned char *plat_page(int i) { (void)i; return screen; }
int plat_back(void) { return 0; }
/* (nothing to change over or wait for. But a tap shorter than a picture takes is likelier to be seen if
 * the keys are looked at twice in it) */
void plat_flip(void)
{
	if (playing && taken)
		tapped |= held();
}
void plat_wait(void) { }

void plat_play(int on)
{
	playing = on;
	tapped = 0;
	hold_keys(on);
}

int plat_lost(void)
{
	const int l = lost && !closed;		/* (closed, there's nothing of ours to draw on) */

	lost = 0;
	return l;
}

int plat_closed(void) { return closed; }

/* What's held, and one key typed since the last time. In play it's asked every picture, and the desktop only
 * every third time, as that takes longer. Else it waits a little for a key, and leaves the processor to the
 * desktop. (No key typed is told twice in a row without a 0 between, as it would look held) */
unsigned plat_keys(void)
{
	static int look, told;
	struct nug_event e;
	unsigned k = 0;
	int n;

	if (!in_front())
		wait_front(-1);
	if (playing) {
		if (!closed)
			hold_keys(1);		/* (it was behind for a while) */
		k = held() | tapped;
		tapped = 0;
	}
	if (!playing || ++look >= 3) {
		look = 0;
		for (n = nug_event(&e, playing || ntaps || told ? 0 : 50); n > 0; n = nug_event(&e, 0))
			heard(&e);
		if (n < 0)
			closed = 1;
	}
	if (told)
		told = 0;
	else if (ntaps) {
		k |= taps[0];
		ntaps--;
		for (n = 0; n < (int)ntaps; n++)
			taps[n] = taps[n + 1];
		told = 1;
	}
	return k;
}

/* (no sound: nothing asks for it) */
