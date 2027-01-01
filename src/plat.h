/* SPDX-License-Identifier: GPL-2.0-only */
/* plat.h: what each machine does for the game. Everything else is the same on
 * every machine, so a new one needs only a file with these in it. plat_mac.c is
 * the Macintosh's; tools/sim/plat_sim.c and tests/fakeplat.h have small ones. */
#ifndef PLAT_H
#define PLAT_H

#define SW	512		/* the screen: a bit a pixel, 1 black */
#define SH	342
#define STRIDE	64		/* bytes a row */

enum {	/* keys, held down */
	K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_SHOOT = 16,
	K_PAUSE = 32, K_QUIT = 64, K_OK = 128,	/* (K_OK: Return) */
	K_PASS = 256,		/* (without the puck, it calls for one) */
	K_CALL = 512,		/* calls for a pass back */
	K_TEST = 1024,		/* the speed test, in the menu */
	K_PULL = 2048,		/* pull your goalie */
	K_BOX = 4096, K_MENU = 8192	/* the box score, and back to the menu from it */
};

int plat_open(const char *self);	/* 0 if the screen can't be had (self: the program's own file) */
const unsigned char *plat_art(unsigned long *n);	/* the pictures, n bytes; 0 if there are none */
void plat_close(void);			/* the screen and keys back as they were */
void plat_sorry(const char *why);	/* says why it can't start, till a key. (Only with the screen given back) */
unsigned char *plat_page(int i);	/* the two pages */
int plat_back(void);			/* the one that isn't shown: 0 or 1 */
void plat_flip(void);			/* show it from the next blank */
void plat_wait(void);			/* till the page not shown is free to draw on */
unsigned long plat_ticks(void);		/* blanks so far, 60 a second */
unsigned plat_keys(void);		/* what's held; a tap between reads counts */
int plat_closed(void);			/* the desktop wants us gone */
void plat_beep(int hz, int ms);		/* one voice */
void plat_tune(const char *tune);	/* notes in turn, while the game goes on, as Nugget writes them: "T140 V6 C5/8 R/8 E5/4." */
void *plat_mem(unsigned long n);	/* n bytes for good, or 0 */
/* the few bytes kept from one time to the next. Saving may fail (a locked disk), and the game goes on */
void plat_save(const void *from, int n);
int plat_load(void *to, int n);		/* how many there were */

#endif
