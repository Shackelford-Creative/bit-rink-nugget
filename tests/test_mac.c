/* SPDX-License-Identifier: GPL-2.0-only */
/* test_mac.c: the Macintosh part's tests, against a made-up Nugget Linux: what
 * it asks for, what it makes of the keys, and that it gives everything back */
#include "check.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>

static int fake_open(const char *name, int flags, ...);
static long fake_write(int fd, const void *from, unsigned long n);
static int fake_unlink(const char *name);
static long fake_read(int fd, void *to, unsigned long n);
static int fake_ioctl(int fd, unsigned long what, ...);
static long fake_lseek(int fd, long to, int how);
static int fake_close(int fd);
#define open	fake_open
#define read	fake_read
#define ioctl	fake_ioctl
#define lseek	fake_lseek
#define close	fake_close
#define write	fake_write
#define unlink	fake_unlink
#include "../src/nugget.c"
#include "../src/plat_mac.c"
#undef open
#undef read
#undef ioctl
#undef lseek
#undef close
#undef write
#undef unlink
#include <stdarg.h>

static unsigned char screens[2][STRIDE * SH];
static unsigned long blanks;			/* the kernel's count of them */
static int page_shown, grabbed, lent, windows, closed_windows, notes;	/* what the game has done or holds */
static int old_kernel, not_a_plus, busy, no_keyboard;	/* what the test wants to go wrong */
static struct input_event queue[64];		/* key events waiting, */
static int queued, events[8], nevents;		/* ... and the desktop's */

int nug_init(void) { return 0; }
void nug_about(const char *t) { (void)t; }
int nug_window(int w, int h, int f, const char *t) { (void)w, (void)h, (void)f, (void)t; return ++windows; }
int nug_fullscreen(int on) { if (on && busy) return 0; lent = on; return on; }
void nug_tone(int hz, int ms) { (void)hz, (void)ms; notes++; }
void nug_play(const char *tune) { notes += !!*tune; }
static char said[200];				/* the words put in a window */
void nug_close(int win) { (void)win; closed_windows++; }
void nug_text(int win, int x, int y, int font, int color, const char *s, int n)
{
	(void)win, (void)x, (void)y, (void)font, (void)color;
	snprintf(said + strlen(said), sizeof said - strlen(said), "%.*s", n, s);
}
/* (asked to wait with nothing there, it's someone pressing a key) */
int nug_event(struct nug_event *e, int ms)
{
	if (!nevents && ms >= 0)
		return 0;
	e->type = nevents ? events[--nevents] : NUG_KEY;
	return 1;
}

/* the program's own file: some program, 20 bytes of pictures, the desktop's mark */
static const unsigned char whole[] = "the program itselfpictures....\0\0\0\024BRA1NUGAPP1\n";
static unsigned char file[64];
static long file_n, file_at;
static int files_open;

static void new_file(void) { memcpy(file, whole, file_n = sizeof whole - 1); }
static int fake_close(int fd) { files_open -= fd == 12; return 0; }
static long fake_lseek(int fd, long to, int how)
{
	return fd == 12 ? file_at = how == SEEK_END ? file_n + to : to : -1;
}

/* the apps disk's one file, and the file in memory it goes by */
static unsigned char on_disk[64], in_memory[64];
static int disk_n = -1, memory_n = -1, folder, locked, asked, flushed;

static int fake_unlink(const char *name) { (void)name; memory_n = -1; return 0; }
static long fake_write(int fd, const void *from, unsigned long n)
{
	if (fd != 13)
		return -1;
	memcpy(in_memory, from, memory_n = n);
	return n;
}

/* the desktop's disk work: copying each way, the folder, and writing it all out */
int nug_disk(const char *req, void (*k)(const char *, void *), void *ctx)
{
	(void)k, (void)ctx;
	asked++;
	if (!strcmp(req, "c\t@0:NugPrefs:" GAME "\t/tmp/.bitrink")) {
		if (disk_n < 0)
			return -1;
		memcpy(in_memory, on_disk, memory_n = disk_n);
	} else if (locked)
		return -1;
	else if (!strcmp(req, "k\t@0:NugPrefs"))
		folder = 1;
	else if (!strcmp(req, "x\t@0:NugPrefs:" GAME))
		disk_n = -1;
	else if (!strcmp(req, "c\t/tmp/.bitrink\t@0:NugPrefs:" GAME)) {
		if (!folder || disk_n >= 0 || memory_n < 0)
			return -1;
		memcpy(on_disk, in_memory, disk_n = memory_n);
	} else if (!strcmp(req, "f\t@0"))
		flushed++;
	else
		CHECK(0, "asked the desktop for %s", req);
	return 0;
}

/* the screen is 10, the keyboard 11, the program itself 12 and the file in memory 13 */
static int fake_open(const char *name, int flags, ...)
{
	if (!strcmp(name, "/tmp/.bitrink")) {
		if (flags & O_CREAT)
			memory_n = 0;
		return memory_n < 0 ? -1 : 13;
	}
	if (!strcmp(name, "game")) {
		files_open++;
		return 12;
	}
	if (!strcmp(name, "/dev/fb0"))
		return 10;
	return !strcmp(name, "/dev/input/event0") && !no_keyboard ? 11 : -1;
}

/* ... and each gives what the test put there */
static long fake_read(int fd, void *to, unsigned long n)
{
	int k = n / sizeof queue[0];

	if (fd == 13) {
		n = (long)n < memory_n ? n : (unsigned long)memory_n;
		memcpy(to, in_memory, n);
		return n;
	}
	if (fd == 12) {
		if ((long)n > file_n - file_at)
			n = file_n - file_at;
		memcpy(to, file + file_at, n);
		file_at += n;
		return n;
	}
	if (fd != 11 || !queued)
		return -1;
	if (k > queued)
		k = queued;
	memcpy(to, queue, k * sizeof queue[0]);
	memmove(queue, queue + k, (queued -= k) * sizeof queue[0]);
	return k * sizeof queue[0];
}

/* what the game asks of the screen and the keyboard, and each way that can be refused */
static int fake_ioctl(int fd, unsigned long what, ...)
{
	va_list a;

	(void)fd;
	va_start(a, what);
	switch (what) {
	case FBIOGET_FSCREENINFO:
		va_arg(a, struct fb_fix_screeninfo *)->smem_start = (unsigned long)screens[0];
		break;
	case MACPLUSFB_ALT:
		if (not_a_plus)
			return -1;
		*va_arg(a, unsigned long *) = (unsigned long)screens[1];
		break;
	case MACPLUSFB_VBLADDR:
		if (old_kernel)
			return -1;
		*va_arg(a, unsigned long *) = (unsigned long)&blanks;
		break;
	case MACPLUSFB_VBLS:
		*va_arg(a, unsigned long *) = blanks;
		break;
	case MACPLUSFB_WAITVBL:
		blanks++;
		break;
	case MACPLUSFB_PAGE:
		page_shown = va_arg(a, int);
		return blanks & 0x7fffffff;
	case EVIOCGRAB:
		grabbed = va_arg(a, int);
		break;
	}
	va_end(a);
	return 0;
}

/* an event for the game to find */
static void key_goes(int code, int down)
{
	memset(&queue[queued], 0, sizeof queue[0]);
	queue[queued].type = EV_KEY, queue[queued].code = code, queue[queued++].value = down;
}

/* (its own state back to how a new program has it) */
static void again(void)
{
	new_file();
	free(art), art = 0, art_size = 0;
	back = 1, fbfd = kfd = -1, full = 0, count = 0, held = tapped = 0;
	memset(down, 0, sizeof down);
	page_shown = grabbed = lent = queued = nevents = windows = closed_windows = said[0] = 0;
	old_kernel = not_a_plus = busy = no_keyboard = 0;
}

/* it opens, flips, waits and gives everything back */
static void screen(void)
{
	group = "screen";
	again();
	CHECK(plat_open("game"), "opens");
	CHECK(lent && grabbed && windows, "has the screen and the keys");
	CHECK(plat_page(0) == screens[0] && plat_page(1) == screens[1], "the two pages");
	CHECK(plat_back() == 1, "the first page shows at the start");
	plat_wait();	/* (and it's free to draw on at once: this would never return) */
	plat_flip();
	CHECK(page_shown == 1 && plat_back() == 0, "flips");
	plat_close();
	CHECK(page_shown == 0, "the desktop's page shows again");
	CHECK(!lent && !grabbed, "gives the screen and the keys back");
}

/* the pictures at the end of the program's file, whole or spoiled */
static void pictures(void)
{
	unsigned long n;

	group = "pictures";
	again();
	CHECK(plat_open("game") && plat_art(&n) && n == 20 && !memcmp(plat_art(&n), "pictures....\0\0\0\024BRA1", 20),
	      "read from the end of the program's file");
	CHECK(!files_open, "and the file's closed");
	plat_close();
	again(), file[file_n - 9] = '2';
	CHECK(!plat_open("game") && !lent && !grabbed && !files_open && strstr(said, "pictures"), "none there: the screen isn't taken, and it says so");
	again(), file[file_n - 13] = 200;
	CHECK(!plat_open("game") && !files_open, "more than the file has");
	again(), file[file_n - 16] = 1;
	CHECK(!plat_open("game"), "far too many");
	again(), file_n = 7;
	CHECK(!plat_open("game"), "a file that's too short");
	again();
	CHECK(!plat_open(0) && !plat_open("nothing"), "no file");
}

/* the record, to the disk and back, and with a locked disk */
static void keeping(void)
{
	unsigned char b[34], got[34];
	int i;

	group = "what's kept";
	again();
	plat_open("game");
	for (i = 0; i < 34; i++)
		b[i] = i * 7;
	CHECK(!plat_load(got, 34), "nothing at first");
	plat_save(b, 34);
	CHECK(flushed == 1 && disk_n == 34 && memory_n < 0, "on the disk, and the file in memory gone");
	CHECK(plat_load(got, 34) == 34 && !memcmp(b, got, 34) && memory_n < 0, "and back");
	b[3]++;
	plat_save(b, 34);
	CHECK(plat_load(got, 34) == 34 && !memcmp(b, got, 34), "over the one before");
	locked = 1, b[3]++;
	plat_save(b, 34);
	CHECK(plat_load(got, 34) == 34 && got[3] == b[3] - 1, "a locked disk keeps what it had");
	locked = 0;
	plat_close();
}

/* the kernel's count going past its end */
static void wraps(void)
{
	group = "the count of blanks";
	again();
	blanks = 0xffffffff;
	plat_open("game");
	CHECK(plat_ticks() == 0x7fffffff, "31 bits of it");
	plat_flip();
	blanks = 0;
	plat_wait();
	CHECK(plat_ticks() == 0, "past the end");
	plat_close();
}

/* what's missing or busy: the game doesn't start, and keeps nothing it took */
static void refusals(void)
{
	group = "refusals";
	again(), not_a_plus = 1;
	CHECK(!plat_open("game") && !lent && strstr(said, "Plus, SE or Classic"), "no second page, and it says so");
	again(), busy = 1;
	CHECK(!plat_open("game") && !grabbed && strstr(said, "screen"), "the desktop can't lend the screen, and it says so");
	plat_close();
	again(), no_keyboard = 1;
	CHECK(!plat_open("game") && !lent && strstr(said, "keyboard"), "no keyboard: the screen goes back, and it says so");
	CHECK(windows == closed_windows, "no window left: %d opened, %d closed", windows, closed_windows);
	again(), old_kernel = 1, blanks = 5;
	CHECK(plat_open("game") && plat_ticks() == 5, "an older kernel's count");
	plat_flip();
	plat_wait();
	CHECK(plat_ticks() == 6, "and its wait");
	plat_close();
}

/* each key does its one thing */
static void the_keys(void)
{
	static const struct { int code; unsigned k; } all[] = {
		{ KEY_UP, K_UP }, { KEY_W, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_S, K_DOWN }, { KEY_LEFT, K_LEFT },
		{ KEY_A, K_LEFT }, { KEY_RIGHT, K_RIGHT }, { KEY_D, K_RIGHT }, { KEY_SPACE, K_SHOOT },
		{ KEY_G, K_PULL }, { KEY_T, K_TEST }, { KEY_B, K_BOX }, { KEY_M, K_MENU }, { KEY_X, K_PASS }, { KEY_TAB, K_PASS }, { KEY_C, K_CALL },
		{ KEY_P, K_PAUSE }, { KEY_Q, K_QUIT }, { KEY_ESC, K_QUIT }, { KEY_ENTER, K_OK }, { KEY_KPENTER, K_OK },
	};
	unsigned i;

	group = "keys";
	again();
	plat_open("game");
	for (i = 0; i < sizeof all / sizeof all[0]; i++) {
		key_goes(all[i].code, 1);
		CHECK(plat_keys() == all[i].k, "key %d", all[i].code);
		CHECK(plat_keys() == all[i].k, "key %d, held", all[i].code);
		key_goes(all[i].code, 0);
		CHECK(plat_keys() == 0, "key %d, let go", all[i].code);
	}
	key_goes(KEY_SPACE, 1), key_goes(KEY_SPACE, 0);
	CHECK(plat_keys() == K_SHOOT && plat_keys() == 0, "a tap between two looks counts once");
	key_goes(KEY_UP, 1), key_goes(KEY_RIGHT, 1);
	CHECK(plat_keys() == (K_UP | K_RIGHT), "two at once");
	key_goes(KEY_LEFT, 1), key_goes(KEY_A, 1), key_goes(KEY_RIGHT, 0), key_goes(KEY_UP, 0);
	plat_keys();
	key_goes(KEY_A, 0);
	CHECK(plat_keys() == K_LEFT, "the arrow still held when A is let go");
	key_goes(KEY_LEFT, 0);
	for (i = 0; i < 20; i++)
		key_goes(KEY_SPACE, 1), key_goes(KEY_SPACE, 0);
	CHECK(plat_keys() == K_SHOOT && !queued, "a long queue is read to its end");
	CHECK(plat_keys() == 0, "nothing left");
	plat_close();
}

/* the desktop's word that it's over */
static void closing(void)
{
	int i, n = 0;

	group = "closing";
	again();
	plat_open("game");
	events[0] = NUG_CLOSED, events[1] = NUG_OTHER, nevents = 2;
	for (i = 0; i < 16; i++)
		n += plat_closed();
	CHECK(n > 0 && plat_closed(), "hears the desktop, and doesn't forget");
	plat_beep(440, 20);
	plat_tune("C5/8");
	CHECK(notes == 2, "a beep and a tune");
	plat_close();
}

int main(void)
{
	screen();
	pictures();
	keeping();
	wraps();
	refusals();
	the_keys();
	closing();
	return checked("Macintosh part");
}
