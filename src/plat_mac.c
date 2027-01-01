/* SPDX-License-Identifier: GPL-2.0-only */
/* plat_mac.c: the Macintosh Plus, SE and Classic, on Nugget Linux's desktop
 *
 * The whole screen, borrowed from the desktop, with the Plus's two pages: one
 * drawn on while the other shows, changed over at the vertical blank. After
 * Nugget's own sdk/template/game.c.
 */
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include "nugapp.h"
#include "plat.h"
#include "game.h"
#include "version.h"

#define MACPLUSFB_PAGE		_IOW('F', 0x90, int)		/* show page 0 or 1 */
#define MACPLUSFB_VBLS		_IOR('F', 0x91, unsigned long)	/* blanks so far */
#define MACPLUSFB_ALT		_IOR('F', 0x92, unsigned long)	/* the second page's address */
#define MACPLUSFB_WAITVBL	_IOW('F', 0x93, unsigned long)	/* sleep till a blank after n */
#define MACPLUSFB_VBLADDR	_IOR('F', 0x95, unsigned long)	/* the blank counter's address */

static unsigned char *page[2];		/* the two, in the Mac's own screen memory */
static int back = 1;			/* the one that isn't showing */
static int fbfd = -1, kfd = -1;		/* the screen, and the keyboard */
static int full;			/* the whole screen is ours */
static unsigned long flipped;		/* the count when the pages last changed */
static volatile unsigned long *count;	/* the kernel's blank counter, read in place */
static unsigned char down[KEY_MAX / 8 + 1];	/* each key, as the kernel has it */
static unsigned tapped;			/* K_ bits pressed since plat_keys last looked */

/* (a game would have to run for a year to get through 31 bits) */
unsigned long plat_ticks(void)
{
	unsigned long v = 0;

	if (count)
		return *count & 0x7fffffff;
	ioctl(fbfd, MACPLUSFB_VBLS, &v);	/* (an older kernel) */
	return v & 0x7fffffff;
}

/* The pictures (ART_FILE, in game.h) are at the end of the program's own file, as
 * they have terms of their own: NAME-AND-LOOK.md. Last come its length, "BRA1"
 * and the 8 bytes that tell the desktop it's an app. */
#define ART_MOST	32768			/* (more than that isn't ours) */
static unsigned char *art;
static unsigned long art_size;

/* the pictures, from the end of the file self. It leaves art at 0 if anything isn't as it should be */
static void read_art(const char *self)
{
	unsigned char end[16];
	unsigned long n;
	int fd = self ? open(self, O_RDONLY) : -1;
	long all;

	if (fd < 0)
		return;
	all = lseek(fd, 0, SEEK_END);
	if (all > (long)sizeof end && lseek(fd, all - sizeof end, SEEK_SET) >= 0 &&
	    read(fd, end, sizeof end) == sizeof end && !memcmp(end + 4, "BRA1NUGAPP1\n", 12)) {
		n = (unsigned long)end[0] << 24 | (unsigned long)end[1] << 16 | end[2] << 8 | end[3];
		if (n > 8 && n <= ART_MOST && (long)n <= all - 8 && (art = malloc(n))) {
			if (lseek(fd, all - 8 - (long)n, SEEK_SET) >= 0 && read(fd, art, n) == (long)n)
				art_size = n;
			else
				free(art), art = 0;
		}
	}
	close(fd);
}

const unsigned char *plat_art(unsigned long *n) { *n = art_size; return art; }

static int win;				/* our window on the desktop, behind the whole screen */

/* a small window on the desktop with the reason in it, until a key, a click or its close box. (Without
 * it, a game that can't start is only an icon that does nothing) */
void plat_sorry(const char *why)
{
	static const char head[] = GAME " can't start.";
	struct nug_event e;

	if (win > 0)
		nug_close(win);
	win = nug_window(330, 64, 0, GAME);
	if (win < 0)
		return;
	nug_text(win, 12, 10, NUG_SYSTEM, NUG_TEXT_BLACK, head, sizeof head - 1);
	nug_text(win, 12, 34, NUG_SYSTEM, NUG_TEXT_BLACK, why, strlen(why));
	while (nug_event(&e, -1) > 0)
		if (e.type == NUG_KEY || e.type == NUG_DOWN)
			break;
		else if (e.type == NUG_CLOSED)
			return;			/* (it's gone already) */
	nug_close(win);
}

/* plat_open's way out: everything back, and the reason */
static int refuse(const char *why)
{
	plat_close();
	plat_sorry(why);
	return 0;
}

/* (each thing that can be refused is asked for before the screen is taken) */
int plat_open(const char *self)
{
	struct fb_fix_screeninfo fix;
	unsigned long alt = 0, a = 0;

	if (nug_init() < 0)
		return 0;
	nug_about(GAME " " VERSION "\nA retro hockey game. Arrows skate, Space shoots, X passes, G pulls the goalie, P pauses, Q quits.");
	/* (a window first: the desktop's "Opening..." box goes then) */
	win = nug_window(240, 40, NUG_REDRAWS | NUG_DIRECT | NUG_NOPOINTER, GAME);
	if (win < 0)
		return 0;
	read_art(self);
	if (!art)
		return refuse("Its pictures are missing. Please copy it again.");
	fbfd = open("/dev/fb0", O_RDWR);
	if (fbfd < 0 || ioctl(fbfd, FBIOGET_FSCREENINFO, &fix) ||
	    ioctl(fbfd, MACPLUSFB_ALT, &alt) || !alt)
		return refuse("It needs a Macintosh Plus, SE or Classic.");	/* (no second page) */
	if (!nug_fullscreen(1))
		return refuse("The desktop can't lend it the screen.");
	full = 1;
	page[0] = (unsigned char *)fix.smem_start;
	page[1] = (unsigned char *)alt;
	if (ioctl(fbfd, MACPLUSFB_VBLADDR, &a) == 0 && a)
		count = (volatile unsigned long *)a;
	flipped = plat_ticks() - 1;
	kfd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
	if (kfd < 0)			/* (no keys, no way out: give it all back) */
		return refuse("It can't read the keyboard.");
	ioctl(kfd, EVIOCGRAB, 1);	/* (the keys ours, not the desktop's) */
	return 1;
}

/* (also when the game can't start, so each part only undoes what was done) */
void plat_close(void)
{
	if (kfd >= 0)
		ioctl(kfd, EVIOCGRAB, 0);
	if (full) {
		if (back == 0)		/* (the desktop's page is the first) */
			plat_flip();
		nug_fullscreen(0);
	}
	full = 0;
}

unsigned char *plat_page(int i) { return page[i]; }
int plat_back(void) { return back; }

/* the kernel changes the pages at the next blank, and says which that is counted from */
void plat_flip(void)
{
	flipped = ioctl(fbfd, MACPLUSFB_PAGE, back) & 0x7fffffff;
	back ^= 1;
}

/* the page is free once a blank has gone by since the flip. (Sleeping till then is for an older
 * kernel, whose count can't be read in place) */
void plat_wait(void)
{
	if (!count)
		ioctl(fbfd, MACPLUSFB_WAITVBL, flipped);
	else
		while (plat_ticks() == flipped)
			;
}

/* what each key does; two that do the same thing are two keys all the same */
static const struct { unsigned short code, k; } does[] = {
	{ KEY_UP, K_UP }, { KEY_W, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_S, K_DOWN },
	{ KEY_LEFT, K_LEFT }, { KEY_A, K_LEFT }, { KEY_RIGHT, K_RIGHT }, { KEY_D, K_RIGHT },
	{ KEY_SPACE, K_SHOOT }, { KEY_X, K_PASS }, { KEY_TAB, K_PASS }, { KEY_C, K_CALL },
	{ KEY_P, K_PAUSE }, { KEY_Q, K_QUIT }, { KEY_ESC, K_QUIT },
	{ KEY_G, K_PULL }, { KEY_T, K_TEST }, { KEY_B, K_BOX }, { KEY_M, K_MENU }, { KEY_ENTER, K_OK }, { KEY_KPENTER, K_OK },
};
static unsigned held;			/* K_ bits that are down now */

/* held, from down: any of the keys that do a thing will do */
static void look(void)
{
	unsigned i;

	held = 0;
	for (i = 0; i < sizeof does / sizeof does[0]; i++)
		if (down[does[i].code >> 3] & 1 << (does[i].code & 7))
			held |= does[i].k;
}

/* every key event since the last time, so that even a tap shorter than a picture counts once */
unsigned plat_keys(void)
{
	struct input_event ev[16];
	unsigned now;
	int n, i;

	while ((n = read(kfd, ev, sizeof ev)) > 0)
		for (i = 0; i < n / (int)sizeof ev[0]; i++) {
			unsigned char *d = &down[(ev[i].code & KEY_MAX) >> 3], bit = 1 << (ev[i].code & 7);

			if (ev[i].type != EV_KEY)
				continue;
			*d = ev[i].value ? *d | bit : *d & ~bit;
			look();
			tapped |= held;
		}
	now = held | tapped;
	tapped = 0;
	return now;
}

/* (asked every picture, but the desktop's messages only every eighth time) */
int plat_closed(void)
{
	static int look, closed;
	struct nug_event e;

	if (!(++look & 7))
		while (nug_event(&e, 0) > 0)
			if (e.type == NUG_CLOSED)
				closed = 1;
	return closed;
}

/* On the apps disk, in the folder where the desktop and its apps keep theirs:
 * the desktop's disk helper does it, by way of a file in memory */
#define KEEP_TMP	"/tmp/.bitrink"		/* in memory */
#define KEEP_AT		"@0:NugPrefs:" GAME	/* on the apps disk, as nug_disk names it */

/* nug_disk takes a letter and up to two names, with tabs between: c copies, x deletes, k makes a
 * folder, and f writes out what the disk still owes */

/* copied from the disk into memory, and read from there */
int plat_load(void *to, int n)
{
	int fd, got = 0;

	unlink(KEEP_TMP);
	if (nug_disk("c\t" KEEP_AT "\t" KEEP_TMP, 0, 0) < 0)
		return 0;
	fd = open(KEEP_TMP, O_RDONLY);
	if (fd >= 0) {
		got = read(fd, to, n);
		close(fd);
	}
	unlink(KEEP_TMP);
	return got > 0 ? got : 0;
}

/* written in memory, and copied to the disk from there */
void plat_save(const void *from, int n)
{
	int fd = open(KEEP_TMP, O_WRONLY | O_CREAT | O_TRUNC, 0600), ok;

	if (fd < 0)
		return;
	ok = write(fd, from, n) == n;
	close(fd);
	if (ok) {
		/* (the folder, if it isn't there; the old one out, the new one in) */
		nug_disk("k\t@0:NugPrefs", 0, 0);
		nug_disk("x\t" KEEP_AT, 0, 0);
		nug_disk("c\t" KEEP_TMP "\t" KEEP_AT, 0, 0);
		nug_disk("f\t@0", 0, 0);		/* (written out) */
	}
	unlink(KEEP_TMP);
}

void plat_beep(int hz, int ms) { nug_tone(hz, ms); }
void plat_tune(const char *tune) { nug_play(tune); }
void *plat_mem(unsigned long n) { return malloc(n); }
