/* SPDX-License-Identifier: GPL-2.0-only */
/* fakeplat.h: a machine for the tests: two pages of memory with guards round
 * them, a clock the test moves, and keys the test holds */
#include "../src/engine.h"
#include "../src/draw.h"
#include "../src/game.h"

#define PAGE	(STRIDE * SH)
#define GUARD	256		/* bytes before and after everything, */
#define MARK	0xA5		/* ... full of this */

static unsigned char paper[2][GUARD + PAGE + GUARD] __attribute__((aligned(8)));
/* what plat_mem gave out */
static struct { unsigned char *p; unsigned long n; } blocks[80];
static int nblocks, shown, flips, opens, closes, beeps;	/* (how often each was called) */
static int no_memory;		/* the test wants plat_mem to fail */
static unsigned long ticks, flipped_at;	/* the clock, and when the page last changed */
static unsigned long frame_ticks = 2;	/* how many blanks each wait takes */
static unsigned keys;		/* what's held, K_ bits */
static int closed;		/* the desktop wants the game gone */
static void (*each_frame)(void);	/* called before the keys are read */

/* (src/plat.h says what each is for) */
int plat_open(const char *self) { (void)self; opens++; return 1; }

/* the pictures, as they are in art/ (the tests run from the repository's top);
 * art_cut and art_mark spoil them */
static int art_cut, art_mark = -1;
const unsigned char *plat_art(unsigned long *n)
{
	static unsigned char art[32768];
#ifdef LISA
	FILE *f = fopen(ART_LISA, "rb");
#else
	FILE *f = fopen(ART_FILE, "rb");
#endif

	*n = f ? fread(art, 1, sizeof art, f) : 0;
	if (f)
		fclose(f);
	if (art_cut)
		*n /= 2;
	if (art_mark >= 0)
		art[art_mark] ^= 1;
	return *n ? art : 0;
}
void plat_close(void) { closes++; }
static int sorries;		/* how often the game said it can't start */
void plat_sorry(const char *why) { (void)why; sorries++; }
unsigned char *plat_page(int i) { return paper[i] + GUARD; }
int plat_back(void) { return !shown; }
void plat_flip(void) { shown = !shown; flips++; flipped_at = ticks; }
void plat_wait(void) { ticks += frame_ticks; }
unsigned long plat_ticks(void) { return ticks; }
unsigned plat_keys(void) { if (each_frame) each_frame(); return keys; }
int plat_closed(void) { return closed; }
#ifdef LISA
static int playing, plays, lost;	/* (lost: the test had something over the window) */
void plat_play(int on) { playing = on; plays++; }
int plat_free(void) { return 28; }
int plat_lost(void) { int l = lost; lost = 0; return l; }
#endif
void plat_beep(int hz, int ms) { beeps++; (void)hz; (void)ms; }
static int tunes;
void plat_tune(const char *tune) { tunes++; (void)tune; }

/* what the game keeps from one time to the next */
static unsigned char saved[64];
static int nsaved, saves;
void plat_save(const void *from, int n) { memcpy(saved, from, nsaved = n); saves++; }
int plat_load(void *to, int n) { n = n < nsaved ? n : nsaved; memcpy(to, saved, n); return n; }

void *plat_mem(unsigned long n)
{
	unsigned char *p;

	if (no_memory)
		return 0;
	p = malloc(GUARD * 2 + n);
	memset(p, MARK, GUARD * 2 + n);
	blocks[nblocks].p = p, blocks[nblocks++].n = n;
	return p + GUARD;
}

/* a guard is as it was */
static int marked(const unsigned char *p)
{
	int i;

	for (i = 0; i < GUARD; i++)
		if (p[i] != MARK)
			return 0;
	return 1;
}

/* (before the first drawing) */
static void guard_pages(void)
{
	int i;

	for (i = 0; i < 2; i++) {
		memset(paper[i], MARK, GUARD);
		memset(paper[i] + GUARD + PAGE, MARK, GUARD);
#ifdef LISA
		memset(paper[i] + GUARD, MARK, PAGE);
#endif
	}
}

/* nothing was drawn past the end of anything */
static int inside(void)
{
	int i, ok = 1;

	for (i = 0; i < 2; i++)
		ok &= marked(paper[i]) && marked(paper[i] + GUARD + PAGE);
	for (i = 0; i < nblocks; i++)
		ok &= marked(blocks[i].p) && marked(blocks[i].p + GUARD + blocks[i].n);
#ifdef LISA
	/* the window is a part of the screen: 64 of each row's bytes */
	for (i = 0; i < PAGE; i++)
		if (i % STRIDE >= SW / 8)
			ok &= paper[0][GUARD + i] == MARK;
#endif
	return ok;
}

/* the pixel at (x, y) is black */
static int black(int page, int x, int y) { return plat_page(page)[y * STRIDE + x / 8] >> (7 - x % 8) & 1; }

/* the black pixels in a part of a page */
__attribute__((unused)) static int ink(int page, int x0, int y0, int x1, int y1)
{
	int x, y, n = 0;

	for (y = y0; y < y1; y++)
		for (x = x0; x < x1; x++)
			n += black(page, x, y);
	return n;
}
