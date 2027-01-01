/* SPDX-License-Identifier: GPL-2.0-only */
/* plat_sim.c: the machine part for tools/sim/sim.c, a 68000 with a Mac Plus's
 * screen, clock and speed but none of its ROM, and no Nugget Linux. */
#include "../../src/plat.h"

/* what the simulator answers at these addresses (sim.c). Read: 0 the blanks so far, 8 the keys.
 * Written: 4 the page to show, 12 the end, 16 waiting for a blank (1) or not (0), 20 a beep */
#define REG(n)	(*(volatile unsigned long *)(0xF00000 + (n)))
static int shown;				/* the page that shows */
static unsigned long flipped;			/* the blank count when that changed */
static char *heap = (char *)0x60000;		/* memory not given out yet */

/* (the pictures, which start.S has: this is never given to anyone) */
extern const unsigned char art_start[], art_end[];

/* (plat.h says what each of these is for) */
int plat_open(const char *self) { (void)self; return 1; }
const unsigned char *plat_art(unsigned long *n) { *n = art_end - art_start; return art_start; }
void plat_sorry(const char *why) { (void)why; }
void plat_close(void) { REG(12) = 1; }
unsigned char *plat_page(int i) { return (unsigned char *)(i ? 0x48000 : 0x40000); }
int plat_back(void) { return !shown; }
void plat_flip(void) { shown = !shown; flipped = REG(0); REG(4) = shown; }
void plat_wait(void) { REG(16) = 1; while (REG(0) == flipped) ; REG(16) = 0; }
unsigned long plat_ticks(void) { return REG(0); }
unsigned plat_keys(void) { return REG(8); }
int plat_closed(void) { return 0; }
void plat_beep(int hz, int ms) { REG(20) = (unsigned long)hz << 16 | ms; }
void plat_tune(const char *tune) { (void)tune; REG(20) = 880UL << 16 | 90; }
void plat_save(const void *from, int n) { (void)from, (void)n; }
int plat_load(void *to, int n) { (void)to, (void)n; return 0; }
void *plat_mem(unsigned long n) { void *p = heap; heap += (n + 3) & ~3UL; return p; }

/* (what the compiler may ask for) */
void *memcpy(void *d, const void *s, unsigned long n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned long n) { char *a = d; while (n--) *a++ = c; return d; }
