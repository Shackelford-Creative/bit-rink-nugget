/* SPDX-License-Identifier: GPL-2.0-only */
/* test_lisa.c: the Lisa part's tests, against a made-up Nugget Linux: that the
 * keys it changes always go back, what it makes of the ones held and typed,
 * its window, its pictures and its memory */
#include "check.h"
#include <fcntl.h>
#include <setjmp.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <unistd.h>

static int fake_open(const char *name, int flags, ...);
static long fake_write(int fd, const void *from, unsigned long n);
static int fake_unlink(const char *name);
static long fake_read(int fd, void *to, unsigned long n);
static int fake_ioctl(int fd, unsigned long what, ...);
static long fake_lseek(int fd, long to, int how);
static int fake_close(int fd);
static int fake_time(struct timeval *t, void *zone);
static void fake_exit(int code) __attribute__((noreturn));
#define open	fake_open
#define read	fake_read
#define ioctl	fake_ioctl
#define lseek	fake_lseek
#define close	fake_close
#define write	fake_write
#define unlink	fake_unlink
#define gettimeofday	fake_time
#define _exit	fake_exit
#include "../src/nugget.c"
#include "../src/plat_lisa.c"
#undef open
#undef read
#undef ioctl
#undef lseek
#undef close
#undef write
#undef unlink
#undef gettimeofday
#undef _exit

/* ---- what the test sets, and what the game has done ---- */

static unsigned char glass[90 * 364];		/* the Lisa's screen */
static int behind, off_by, moves;		/* the window's covered; it's that many pixels off */
static int windows, closed_windows, stride;
static char said[200];				/* the words put in a window */
static int mods;				/* the keys held, as the console says */
static int free_kbs;
static struct timeval now;
static jmp_buf gone;				/* (_exit) */
static struct nug_event events[32];		/* what the desktop has to tell, oldest first */
static int nevents, asked_events;
static void (*waited)(void);			/* called when the game waits for an event */

int nug_init(void) { return 0; }
void nug_about(const char *t) { (void)t; }
int nug_window(int w, int h, int f, const char *t) { (void)w, (void)h, (void)f, (void)t; return ++windows; }
int nug_window_at(int w, int h, int f, const char *t, int x, int y)
{
	CHECK(x % 16 == 0 && y > 20 && x + w <= 720 && y + h <= 364, "a window on the screen, at a multiple of 16");
	return nug_window(w, h, f, t);
}
void nug_place(int w, int x, int y) { (void)w; off_by = x & 15, moves++; CHECK(y > 20, "under the menu bar"); }
int nug_direct(int w) { (void)w; return !behind; }
int nug_screen_x(int w) { (void)w; return 96 + off_by; }
unsigned char *nug_screen_at(int w, int x0, int y0, int x1, int y1, int *s)
{
	(void)w, (void)x0, (void)y0, (void)x1, (void)y1;
	*s = stride;
	return behind || off_by & 7 ? 0 : glass + 88 * 90 + (96 + off_by) / 8;
}
int nug_mods(void) { return mods; }
void nug_close(int w) { (void)w; closed_windows++; }
void nug_text(int w, int x, int y, int font, int color, const char *s, int n)
{
	(void)w, (void)x, (void)y, (void)font, (void)color;
	snprintf(said + strlen(said), sizeof said - strlen(said), "%.*s", n, s);
}
/* (asked to wait for good with nothing there, it's someone pressing a key) */
int nug_event(struct nug_event *e, int ms)
{
	asked_events++;
	if (!nevents && ms && waited)
		waited();
	if (!nevents && ms >= 0)
		return 0;
	if (!nevents) {
		e->type = NUG_KEY, e->n = 1, e->key[0] = ' ';
		return 1;
	}
	*e = events[0];
	memmove(events, events + 1, --nevents * sizeof events[0]);
	return 1;
}
static void tell(int type) { memset(&events[nevents], 0, sizeof events[0]); events[nevents++].type = type; }
/* (typed together, as they can come) */
static void type(const char *s)
{
	tell(NUG_KEY);
	memcpy(events[nevents - 1].key, s, events[nevents - 1].n = strlen(s));
}

/* ---- the files: the pictures on the disk, and in memory ---- */

static unsigned char on_disk[9000], in_memory[9000];
static long disk_n, memory_n, memory_at;
static int files_open;

int nug_disk(const char *req, void (*k)(const char *, void *), void *ctx)
{
	(void)k, (void)ctx;
	CHECK(!strcmp(req, "c\t@0:Games:" GAME " Art\t/tmp/.bitrink-art"), "asked the desktop for %s", req);
	if (disk_n < 0)
		return -1;
	memcpy(in_memory, on_disk, memory_n = disk_n);
	return 0;
}
static int fake_unlink(const char *name) { (void)name; memory_n = -1; return 0; }
static long fake_write(int fd, const void *from, unsigned long n) { (void)fd, (void)from, (void)n; return -1; }

/* ---- the console's key tables: three of them, as 0, 1 and 4 ---- */

static unsigned short keymap[3][128], keymap_before[3][128];
static int mixed;			/* how often a held key and a letter could go together */
static int no_console, sets, stop_at;		/* (stop_at: told to stop at that many keys set) */

static int table_at(int t) { return t == 0 ? 0 : t == 1 ? 1 : t == 4 ? 2 : -1; }

static int fake_ioctl(int fd, unsigned long what, ...)
{
	va_list a;
	struct kbentry *e;
	int t, i, n;

	va_start(a, what);
	e = va_arg(a, struct kbentry *);
	va_end(a);
	t = table_at(e->kb_table);
	CHECK(fd == 10, "the console, open");
	if (what == KDGKBENT) {
		e->kb_value = t < 0 ? NO_TABLE : keymap[t][e->kb_index];
		return 0;
	}
	CHECK(what == KDSKBENT && t >= 0, "no new table's made: %d", e->kb_table);
	if (t >= 0)
		keymap[t][e->kb_index] = e->kb_value;
	/* (with the plain table's Space a held key and W in Option's still a letter, W is Option-W to the
	 * desktop, which closes the window) */
	for (i = n = 0; i < 128; i++) {
		n |= keymap[0][i] >> 8 == 7 && i;
		t |= (keymap[1][i] >> 8 == 7) != (keymap[2][i] >> 8 == 7) || (keymap[0][i] >> 8 == 7 && keymap[1][i] >> 8 != 7) ? 64 : 0;
	}
	mixed += n && t & 64;
	if (++sets == stop_at)
		stopped(15);
	return 0;
}

/* the console is 10, the pictures 11 and the memory's count 12 */
static int fake_open(const char *name, int flags, ...)
{
	int fd = -1;

	(void)flags;
	if (!strcmp(name, "/dev/tty0"))
		fd = no_console ? -1 : 10;
	else if (!strcmp(name, "/tmp/.bitrink-art"))
		fd = memory_n < 0 ? -1 : 11, memory_at = 0;
	else if (!strcmp(name, "/proc/meminfo"))
		fd = 12;
	files_open += fd >= 0;
	return fd;
}
static int fake_close(int fd) { files_open -= fd >= 10; return 0; }
static long fake_lseek(int fd, long to, int how)
{
	return fd == 11 ? memory_at = how == SEEK_END ? memory_n + to : to : -1;
}
static long fake_read(int fd, void *to, unsigned long n)
{
	if (fd == 12)
		return snprintf(to, n, "MemTotal:  1900 kB\nMemFree:  3 kB\nMemAvailable:  %d kB\nBuffers: 0 kB\n", free_kbs);
	if (fd != 11)
		return -1;
	if ((long)n > memory_n - memory_at)
		n = memory_n - memory_at;
	memcpy(to, in_memory + memory_at, n);
	memory_at += n;
	return n;
}
static int fake_time(struct timeval *t, void *zone) { (void)zone; *t = now; return 0; }
static void fake_exit(int code) { longjmp(gone, code); }

/* ---- the tests ---- */

static int keys_back(void) { return !memcmp(keymap, keymap_before, sizeof keymap); }

/* (everything as a new program has it) */
static void again(void)
{
	int t, i;

	for (t = 0; t < 3; t++)
		for (i = 0; i < 128; i++)
			keymap_before[t][i] = keymap[t][i] = i ? 0xb00 + t * 0x100 + i : 0x200;
	free(art), art = 0, art_size = 0;
	tty = -1, taken = 0, closed = lost = playing = 0, ntaps = tapped = 0, win = 0;
	behind = off_by = moves = windows = closed_windows = mods = nevents = said[0] = 0;
	mixed = files_open = no_console = sets = stop_at = asked_events = 0;
	waited = 0;
	stride = STRIDE, free_kbs = 60, disk_n = 200, memory_n = -1;
	memset(on_disk, 7, disk_n);
}

/* the window, the pictures, and everything given back */
static void opening(void)
{
	unsigned long n;

	group = "opening";
	again();
	CHECK(plat_open("game") && plat_page(0) == glass + 88 * 90 + 12, "opens, and draws on the screen itself");
	CHECK(plat_art(&n) && n == 200 && !memcmp(plat_art(&n), on_disk, 200), "the pictures, from the file beside it");
	CHECK(memory_n < 0 && files_open == 1, "the copy in memory's gone: %d open", files_open);
	CHECK(keys_back() && !plat_lost(), "the keys are as they were, and nothing's to be drawn again");
	plat_close();
	CHECK(!files_open, "all closed");

	again(), disk_n = -1;
	CHECK(!plat_open("game") && strstr(said, GAME " Art") && !files_open, "no pictures: it says so");
	CHECK(windows == closed_windows, "no window left: %d opened, %d closed", windows, closed_windows);
	again(), disk_n = 0;
	CHECK(!plat_open("game"), "an empty file");
	again(), disk_n = sizeof on_disk;
	CHECK(!plat_open("game"), "far too large a file");
	again(), no_console = 1;
	CHECK(!plat_open("game") && strstr(said, "keyboard"), "no console: it says so");
	again(), stride = 64;
	CHECK(!plat_open("game") && strstr(said, "screen") && !files_open, "another machine's screen: it says so");
}

static void memory(void)
{
	void *p;

	group = "memory";
	again();
	CHECK((p = plat_mem(1000)), "there's enough");
	free(p);
	free_kbs = LEAST - 1;
	CHECK(!plat_mem(1000), "too little would be left: none, before Nugget stops the game");
}

/* 60 a second from any time of day, never backward */
static void clock_(void)
{
	unsigned long a, b;
	int i;

	group = "clock";
	now.tv_sec = 1900000000, now.tv_usec = 999999;
	a = plat_ticks();
	CHECK(a == 59, "the first second: %lu", a);
	now.tv_sec++, now.tv_usec = 0;
	CHECK(plat_ticks() == 60, "the next");
	for (i = 0, a = 60; i < 400; i++, a = b) {
		now.tv_usec += 16667;
		if (now.tv_usec >= 1000000)
			now.tv_sec++, now.tv_usec -= 1000000;
		b = plat_ticks();
		CHECK(b == a + 1 || b == a || b == a + 2, "even steps: %lu to %lu", a, b);
	}
	CHECK(a >= 459 && a <= 461, "400 sixtieths are 400: %lu", a - 60);
}

/* in play the keys are eight to hold, in every table; out of it they're as they were */
static void holding(void)
{
	static const struct { unsigned char bit; unsigned k; } all[] = {
		{ 0, K_PULL }, { 1, K_PASS }, { 2, K_CALL }, { 3, K_SHOOT }, { 4, K_UP }, { 5, K_LEFT }, { 6, K_DOWN }, { 7, K_RIGHT },
	};
	unsigned i, t;
	int n;

	group = "keys to hold";
	again();
	plat_open("game");
	plat_play(1);
	for (t = 0; t < 3; t++) {
		CHECK(keymap[t][KEY_W] == 0x704 && keymap[t][KEY_KPSLASH] == 0x704, "W and the keypad's up, in table %d", t);
		CHECK(keymap[t][KEY_SPACE] == 0x703 && keymap[t][KEY_X] == keymap[t][KEY_TAB], "Space, X and Tab");
		for (i = n = 0; i < 128; i++)
			n += keymap[t][i] != keymap_before[t][i];
		CHECK(n == NHOLDS + NCALLS, "and no others: %d", n);
	}
	for (i = 0; i < 8; i++) {
		mods = 1 << all[i].bit;
		CHECK(plat_keys() == all[i].k && plat_keys() == all[i].k, "held: %d", all[i].bit);
	}
	mods = 1 << 4 | 1 << 7 | 1 << 3;
	CHECK(plat_keys() == (K_UP | K_RIGHT | K_SHOOT), "three at once");
	mods = 1 << 3, plat_flip(), mods = 0;
	CHECK(plat_keys() == K_SHOOT && plat_keys() == 0, "a tap between two looks counts once");
	plat_play(0);
	CHECK(keys_back(), "all back after play");
	CHECK(!mixed, "a letter with a held key is nothing to the desktop, at any moment: %d", mixed);
	mods = 1;
	CHECK(plat_keys() == 0, "Shift alone is nothing in the menu");
	plat_play(1);
	plat_close();
	CHECK(keys_back(), "and back on leaving");
}

/* however it's told to stop, the keyboard's everyone's */
static void stopping(void)
{
	static int at;

	group = "stopping";
	for (at = 1; at <= 3 * (NHOLDS + NCALLS) * 2; at += 7) {
		again();
		plat_open("game");
		stop_at = at;
		if (!setjmp(gone)) {
			plat_play(1);
			plat_play(0);
			CHECK(at > sets, "it stopped there");
		}
		CHECK(keys_back(), "stopped after %d keys: all back", at);
	}
}

/* the next key typed, and that there's a look without it after */
static unsigned next(void)
{
	int i;
	unsigned k = 0;

	for (i = 0; i < 4 && !k; i++)
		k = plat_keys();
	CHECK(plat_keys() == 0, "let go after %u", k);
	return k;
}

static void typing(void)
{
	static const struct { const char *s; unsigned k; } all[] = {
		{ "w", K_UP }, { "W", K_UP }, { "\033[A", K_UP }, { "s", K_DOWN }, { "\033[B", K_DOWN }, { "a", K_LEFT }, { "\033[D", K_LEFT },
		{ "d", K_RIGHT }, { "\033[C", K_RIGHT }, { " ", K_SHOOT }, { "\r", K_OK }, { "\n", K_OK }, { "t", K_TEST }, { "b", K_BOX },
		{ "m", K_MENU }, { "p", K_PAUSE }, { "q", K_QUIT }, { "\021", K_QUIT }, { "\033", K_QUIT }, { "x", K_PASS }, { "\t", K_PASS },
		{ "c", K_CALL }, { "g", K_PULL }, { "\033[41~", K_PAUSE }, { "\033[42~", K_QUIT }, { "\033[42;5~", K_QUIT },
	};
	unsigned i;

	group = "keys typed";
	again();
	plat_open("game");
	for (i = 0; i < sizeof all / sizeof all[0]; i++) {
		type(all[i].s);
		CHECK(next() == all[i].k, "line %d", i);
	}
	type("\033[5~"), type("z"), type("\033[1;5H"), type("\033OP");
	CHECK(next() == K_PAUSE, "F1's P, and nothing of the rest");
	type("\033["), type("4"), type("1~");
	CHECK(next() == K_PAUSE, "in pieces");
	type("dd"), type("s");
	CHECK(next() == K_RIGHT && next() == K_RIGHT && next() == K_DOWN && next() == 0, "one after the other, each let go between");
	type("aaaaaaaaaaaaaaaaaaaaaaaa");
	for (i = 0; i < 60; i++)
		plat_keys();
	CHECK(!ntaps && !nevents, "a key that repeats doesn't pile up");

	plat_play(1);
	mods = 1 << 7;
	type("\033[41~");
	for (i = 0; i < 3 && !(plat_keys() & K_PAUSE); i++)
		;
	CHECK(i < 3, "P is heard within three looks while a direction's held");
	tell(NUG_DOWN);
	for (i = 0; i < 4 && !(plat_keys() & K_PAUSE); i++)
		;
	CHECK(i < 4, "a click pauses a game");
	asked_events = 0;
	for (i = 0; i < 30; i++)
		plat_keys();
	CHECK(asked_events <= 11, "the desktop isn't asked every picture: %d in 30", asked_events);
	plat_play(0), mods = 0;
	tell(NUG_DOWN);
	CHECK(next() == 0, "and does nothing in the menu");
	plat_close();
}

/* something over the window: the game stands still, with the keys everyone's, until it's gone */
static int waits, were_back;
static void uncover(void) { were_back += keys_back(); if (++waits == 3) behind = 0; }

static void covered(void)
{
	group = "covered";
	again();
	plat_open("game");
	plat_play(1);
	waits = were_back = 0, waited = uncover;
	behind = 1;
	plat_keys();
	CHECK(waits == 3 && were_back == 3, "waits, with the keys as they were: %d, %d", waits, were_back);
	CHECK(plat_lost() && !plat_lost(), "then it's drawn again, once");
	CHECK(!keys_back(), "and the keys are for holding again");
	tell(NUG_EXPOSE);
	plat_keys(), plat_keys(), plat_keys();
	CHECK(plat_lost(), "a part that showed again is drawn too");
	off_by = 5;
	plat_keys();
	CHECK(moves == 1 && !off_by && plat_page(0) == glass + 88 * 90 + 12, "moved to where it can't draw: it goes back");

	behind = 1, tell(NUG_CLOSED);
	waited = 0;
	plat_keys();
	CHECK(!plat_lost(), "closed: nothing's drawn where the window was");
	CHECK(plat_closed() && keys_back(), "closed while it's behind: it doesn't wait on");
	plat_close();
}

int main(void)
{
	opening();
	memory();
	clock_();
	holding();
	stopping();
	typing();
	covered();
	return checked("the Lisa's part");
}
