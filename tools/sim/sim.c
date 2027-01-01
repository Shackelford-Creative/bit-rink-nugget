/* SPDX-License-Identifier: GPL-2.0-only */
/* sim.c: runs the game on a simulated 68000 (Musashi) at a Mac Plus's speed,
 * to see its screens and count what a frame costs.
 *
 *   sim GAME.bin SECONDS LEVEL OUTDIR EVERY
 *
 * Keys come from a simple player here. All the processor is the game's: the
 * real machine's screen takes some of its memory's time and Nugget Linux some
 * more (SHARE=70 in the environment gives the game 70% of it).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "m68k.h"

static unsigned char mem[1 << 20];	/* the program at 1000 (hex), its stack below 40000, two pages, the rest */
static unsigned long long done;		/* cycles so far, but for the slice that's running */
static unsigned long long flips;	/* pictures shown */
static unsigned long long wait_from, waited;	/* since when it's been waiting for a blank, and for how long */
static unsigned long long last_flip;	/* when the latest picture was shown */
static unsigned long long worst, from;	/* the most work in one picture; when the measuring began */
static unsigned shown, beeps, overlong;	/* the page that shows; sounds; pictures over a 30th of a second */
static double hz = 7833600;
static int level, every = 60, over;	/* the level to play; save each so manyth picture; the game's done */
static unsigned start, cost[8];	/* when the menu came up; frames by 60ths taken */
static unsigned *prof;			/* PROF=file: where the time goes, by address */
static const char *dir;

/* cycles so far, and the blanks that makes */
static unsigned long long now(void) { return done + m68k_cycles_run(); }
static unsigned ticks(void) { return now() / (hz / 60.15); }
/* a 68000 stops on a word at an odd address, or code gone astray: say where */
static size_t code;		/* where the program's code ends: nothing should write below */
static void stop(const char *why, unsigned a)
{
	unsigned sp = m68k_get_reg(0, M68K_REG_A7), i;

	printf("%s %x, at %x; on the stack:", why, a, m68k_get_reg(0, M68K_REG_PC));
	for (i = 0; i < 64 && sp + i + 3 < sizeof mem; i += 2) {
		unsigned v = mem[sp + i] << 24 | mem[sp + i + 1] << 16 | mem[sp + i + 2] << 8 | mem[sp + i + 3];
		if (v >= 0x1000 && v < 0x8000) printf(" %x", v);
	}
	puts("");
	exit(1);
}
/* a byte of memory */
static unsigned rd8(unsigned a) { a &= 0xFFFFFF; return a < sizeof mem ? mem[a] : 0; }

/* to the level on the menu, space; then skating about, tapping and shooting */
static unsigned keys(void)
{
	unsigned t = start ? ticks() - start : 0, k = 0;
	static unsigned r, next, held;

	if (!r) r = getenv("SEED") ? atoi(getenv("SEED")) : 1;

	if (t < 240)
		/* (down to the level's row, right, space: each for 10 blanks) */
		return t % 20 >= 10 || t < 20 ? 0 : t < 80 ? 2 : t < 80 + 20 * (unsigned)level ? 8 : t >= 200 && t < 210 ? 16 : 0;
	if (t >= next) {
		r = r * 1103515245 + 12345;
		held = (r >> 16) & 15;
		if ((held & 3) == 3) held &= ~2;
		if ((held & 12) == 12) held &= ~8;
		next = t + 10 + (r >> 24) % 30;
	}
	k = held;
	if ((t & 7) < 3)
		k |= 16;
	return k;
}

/* what the 68000 reads and writes: Musashi calls these. Memory, and plat_sim.c's few addresses */
unsigned m68k_read_memory_8(unsigned a) { return rd8(a); }
unsigned m68k_read_memory_16(unsigned a) { if (a & 1) { stop("odd word read", a); } return rd8(a) << 8 | rd8(a + 1); }
unsigned m68k_read_memory_32(unsigned a)
{
	a &= 0xFFFFFF;
	if (a == 0xF00000) return ticks();
	if (a == 0xF00008) return keys();
	return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2);
}
unsigned m68k_read_disassembler_16(unsigned a) { return rd8(a) << 8 | rd8(a + 1); }
unsigned m68k_read_disassembler_32(unsigned a) { return m68k_read_disassembler_16(a) << 16 | m68k_read_disassembler_16(a + 2); }
void m68k_write_memory_8(unsigned a, unsigned v) { a &= 0xFFFFFF; if (a < code) { stop("write on the program", a); } if (a < sizeof mem) mem[a] = v; else { stop("write off the end", a); } }
void m68k_write_memory_16(unsigned a, unsigned v) { if (a & 1) { stop("odd word write", a); } m68k_write_memory_8(a, v >> 8 & 255); m68k_write_memory_8(a + 1, v & 255); }
/* the page that shows, as a file */
static void picture(void)
{
	char n[300];
	FILE *f;

	snprintf(n, sizeof n, "%s/f%05llu.pbm", dir, flips);
	f = fopen(n, "wb");
	fprintf(f, "P4\n512 342\n");
	fwrite(mem + (shown ? 0x48000 : 0x40000), 1, 64 * 342, f);
	fclose(f);
}
void m68k_write_memory_32(unsigned a, unsigned v)
{
	a &= 0xFFFFFF;
	switch (a) {
	case 0xF00004:		/* a new picture: how long the one before took, once play has settled */
		shown = v;
		if (!start) start = ticks();
		if (ticks() - start > 400) {
			unsigned long long busy = now() - last_flip - waited;
			if (!from) from = now(), flips = 0;
			else { if (busy > worst) worst = busy; if (busy > 2 * hz / 60.15) overlong++; if (busy > 60 * hz / 60.15) printf("%.1f s of work at %.1f s\n", busy / hz, now() / hz); busy /= hz / 60.15; cost[busy > 7 ? 7 : busy]++; }
		}
		waited = 0; last_flip = now(); flips++;
		if (dir && flips % every == 0) picture();
		return;
	case 0xF0000C: over = 1; m68k_end_timeslice(); return;
	case 0xF00010: if (v) wait_from = now(); else waited += now() - wait_from; return;
	case 0xF00014: beeps++; return;
	}
	m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xFFFF);
}
int main(int c, char **v)
{
	FILE *f = fopen(v[1], "rb");
	double s = atof(v[2]);
	size_t n = fread(mem + 0x1000, 1, sizeof mem - 0x1000, f);

	code = 0x1000 + n * 3 / 4;	/* (its code, and not its data after) */
	level = c > 3 ? atoi(v[3]) : 0;
	dir = c > 4 ? v[4] : 0;
	every = c > 5 ? atoi(v[5]) : 60;
	if (getenv("SHARE")) hz *= atof(getenv("SHARE")) / 100;
	mem[1] = 0x04; mem[6] = 0x10;	/* stack at 40000, start at 1000 */
	m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset();
	if (getenv("PROF")) prof = calloc(sizeof *prof, 1 << 16);
	while (!over && done < s * hz) {
		done += m68k_execute(prof ? 97 : 20000);
		if (prof && from) prof[m68k_get_reg(0, M68K_REG_PC) & 0xFFFF]++;
	}
	if (prof) {
		f = fopen(getenv("PROF"), "w");
		for (n = 0; n < 1 << 16; n++) if (prof[n]) fprintf(f, "%zx %u\n", n, prof[n]);
		fclose(f);
	}
	if (getenv("WHERE")) stop("stopped", 0);
	printf("%.1f frames a second; worst frame %.1f%% of a 60th; %u of %llu frames over a 30th; %u beeps\n",
	       flips / ((now() - from) / hz), 100 * worst / (hz / 60.15), overlong, flips, beeps);
	printf("menu up after %.1f s; frames by 60ths of a second of work:", start / 60.15);
	for (n = 0; n < 8; n++) printf(" %u", cost[n]);
	puts("");
	if (flips / ((now() - from) / hz) < 30) {	/* (PLAN.md's least for the Macs) */
		puts("too slow: under 30 frames a second");
		return 1;
	}
	return 0;
}
