/* SPDX-License-Identifier: GPL-2.0-only */
/* plus.c: a stand-in for a Macintosh Plus, enough of one to start Nugget Linux
 * without Apple's ROM: the 68000 (Musashi), 4 MB, the screen's two pages, the
 * VIA's timers, blanks and keyboard, the serial chip, and a mouse. Its "ROM" is
 * empty but for the version word that Nugget's kernel looks at. A floppy drive
 * whose disks are locked, a SCSI hard disk, and no sound. Nugget's kernel and
 * root go straight into memory, as in Nugget's own mame/boot-linux.lua.
 *
 *   plus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk] [-h HARD.hda]
 *
 * IMAGE.bin can be an 800K disk that starts a Mac: it's then started from, by
 * its own loader.
 *
 * What the kernel writes to the modem port goes to standard output. With -o,
 * the screen is saved every EVERYth blank (60) from second FROM on. HARD.hda
 * (tools/plus/mkhd.py) is the disk Nugget is told it started from, and what's
 * written to it is kept. SCRIPT: a
 * line for each thing done, in order of time, in seconds:
 *   12.5 key SPACE .2     a key, and how long it's held (.1)
 *   13 move 100 80        the pointer
 *   13.2 click            (dbl: twice)
 *   13.5 down             the button, held until:
 *   14.5 up
 *   20 type words         typed, and \n for Return
 *   25 disk               the floppy (-d) goes in (without this line: in at the start)
 *   30 mark NAME          the frame rate from here on, as NAME
 *
 * Speed: the 68000's own cycles, and the wait for memory while the screen's
 * being read from it (every other turn, while the beam draws).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "m68k.h"

typedef unsigned long long u64;
#define HZ	7833600			/* cycles a second */
#define FRAME	130240			/* 370 lines of 352 cycles */
#define TOP	0x400000		/* where the memory ends: 4 MB */
#define HARD_MOST	(20 << 20)	/* the largest hard disk, bytes */
static unsigned char ram[TOP];

static u64 now;				/* cycles, at the instruction's start */
static u64 bus;				/* ... and when the memory's next free */
static u64 stalls;			/* cycles spent waiting for it */
static int stopping;
#define E	(now / 10)		/* the VIA's clock */

/* ---- the VIA ---- */
/* its registers, by the names in its data sheet */
static unsigned char ora = 0x7f, orb = 0xff, ddra, ddrb, acr, pcr, ifr, ier, sr;
static unsigned t1latch, t2low;		/* what each timer was set to */
static u64 t1at, t2at, sr_at;		/* when they're done, in E; 0 not running */
static int button_down;
static u64 flips;			/* how often the screen's page changed */
static unsigned blanks, last_flip, lasted[7];	/* how many frames stayed up 1, 2 ... 5, more blanks */

/* ---- the keyboard ---- */
static unsigned char kq[256], kreply, kcmd;	/* what's waiting to go, the answer, the command */
static unsigned char kh, kt;			/* the queue's head and tail (they wrap by themselves) */
static int kreceiving, kanswered;	/* (one answer to each command) */
static u64 kgiveup;			/* when a wait for a key ends with "none" */

/* a byte for the Mac to fetch */
static void kpush(unsigned char b) { kq[kt++] = b; }
/* a key goes down or up, by its number on a Mac */
static void key(int mac, int up)
{
	if (mac & 0x40)			/* (the arrows and the keypad: 0x79 first) */
		kpush(0x79);
	kpush((mac & 0x3f) << 1 | 1 | (up ? 0x80 : 0));
}

/* a command came: whatever was being sent is over */
static void kbd_command(void) { kreceiving = kanswered = 0; }

/* the Mac's ready for the answer */
static void kbd_listen(void)
{
	if (kanswered)
		return;
	kreceiving = 1;
	if (kcmd == 0x16)
		kreply = 0x0b, sr_at = E + 2500;
	else if (kh != kt)
		kreply = kq[kh++], sr_at = E + 2500;
	else if (kcmd == 0x14)
		kreply = 0x7b, sr_at = E + 2500;
	else
		sr_at = 0, kgiveup = E + 195840;
}

/* an answer that's been waiting for a key: one came, or the wait is over */
static void kbd_look(void)
{
	if (!kreceiving || sr_at)
		return;
	if (kh != kt)
		kreply = kq[kh++], sr_at = E + 2500;
	else if (E >= kgiveup)
		kreply = 0x7b, sr_at = E + 1;
}

/* what timer 1 has counted down to */
static unsigned t1now(void) { long long l = (long long)t1at - 2 - (long long)E; return l < 0 ? 0xffff : l; }

static u64 t2start;			/* where timer 2 counts from */

/* the VIA, register r. Reading some of them also answers their interrupt, as on the chip */
static unsigned via_read(int r)
{
	switch (r) {
	case 0: return (orb & ddrb) | (0xf7 & ~ddrb & ~0x01) | (ddrb & 8 ? 0 : button_down ? 0 : 8);
	case 1: ifr &= ~3; return ora;
	case 2: return ddrb;
	case 3: return ddra;
	case 4: ifr &= ~0x40; return t1now() & 255;
	case 5: return t1now() >> 8;
	case 6: return t1latch & 255;
	case 7: return t1latch >> 8;
	case 8: ifr &= ~0x20; return (0xffff & (unsigned)(t2start - E)) & 255;
	case 9: return (0xffff & (unsigned)(t2start - E)) >> 8;
	case 10:
		ifr &= ~4;
		if ((acr & 0x1c) == 0x0c)
			kbd_listen();
		return sr;
	case 11: return acr;
	case 12: return pcr;
	case 13: return ifr | (ifr & ier & 0x7f ? 0x80 : 0);
	case 14: return ier | 0x80;
	}
	return ora;
}

/* ... and written. Bit 6 of port A picks the screen page, which is where pictures are counted */
static void via_write(int r, unsigned v)
{
	switch (r) {
	case 0: orb = v; break;
	case 1: case 15:
		if ((ora ^ v) & 0x40)
			flips++, lasted[blanks - last_flip > 6 ? 6 : blanks - last_flip]++, last_flip = blanks;
		ora = v;
		break;
	case 2: ddrb = v; break;
	case 3: ddra = v; break;
	case 4: case 6: t1latch = (t1latch & 0xff00) | v; break;
	case 7: t1latch = (t1latch & 255) | v << 8; break;
	case 5:
		t1latch = (t1latch & 255) | v << 8;
		t1at = E + t1latch + 2;
		ifr &= ~0x40;
		break;
	case 8: t2low = v; break;
	case 9:
		t2start = E + (v << 8 | t2low);
		t2at = t2start + 1;
		ifr &= ~0x20;
		break;
	case 10:
		sr = v;
		ifr &= ~4;
		if ((acr & 0x1c) == 0x1c)	/* (a command, out to the keyboard) */
			kcmd = v, kbd_command(), sr_at = E + 2500;
		break;
	case 11: acr = v; break;
	case 12: pcr = v; break;
	case 13: ifr &= ~v; break;
	case 14: if (v & 0x80) ier |= v & 0x7f; else ier &= ~v; break;
	}
}

/* timers that have run out, and keyboard bytes that have crossed, raise their interrupts */
static void via_run(void)
{
	while (t1at && E >= t1at)
		ifr |= 0x40, t1at += t1latch + 2;
	if (t2at && E >= t2at)
		ifr |= 0x20, t2at = 0;
	kbd_look();
	if (sr_at && E >= sr_at) {
		sr_at = 0;
		if (kreceiving)
			sr = kreply, kreceiving = 0, kanswered = 1;
		ifr |= 4;
	}
}

/* ---- the serial chip: what's sent, sent; nothing ever comes in ---- */
static struct scc { unsigned char reg, wr1; int ip; u64 busy; } scc[2];	/* B, A */
static unsigned char wr9;		/* the register both share */

/* the serial chip, as little of it as the kernel needs: ready or not, and why it interrupted */
static unsigned scc_read(int off)
{
	struct scc *c = &scc[off >> 1 & 1];
	int r = c->reg;

	if (off & 4)
		return 0;
	c->reg = 0;
	if (r == 0)
		return 0x40 | (now >= c->busy ? 4 : 0);
	if (r == 1)
		return 1;
	if (r == 3 && (off >> 1 & 1))
		return (scc[1].ip ? 0x10 : 0) | (scc[0].ip ? 0x02 : 0);
	return 0;
}

/* ... a byte to send goes to standard output, and takes as long as at 9600 baud */
static void scc_write(int off, unsigned v)
{
	struct scc *c = &scc[off >> 1 & 1];
	int r = c->reg;

	if (off & 4) {
		if (off & 2)
			putchar(v), fflush(stdout);
		c->busy = now + 8160;	/* (9600 baud) */
		c->ip = 0;
		return;
	}
	c->reg = 0;
	if (r == 0) {
		if (v & 0x07 || (v & 0x38) == 0x08)
			c->reg = (v & 7) | ((v & 0x38) == 0x08 ? 8 : 0);
		if ((v & 0x38) == 0x28)
			c->ip = 0;
	} else if (r == 1)
		c->wr1 = v;
	else if (r == 9) {
		wr9 = v;
		if ((v & 0xc0) == 0xc0)
			memset(scc, 0, sizeof scc);
	}
}

/* a byte has gone: ready for the next */
static void scc_run(void)
{
	int i;

	for (i = 0; i < 2; i++)
		if (scc[i].busy && now >= scc[i].busy) {
			scc[i].busy = 0;
			if (scc[i].wr1 & 2)
				scc[i].ip = 1;
		}
}

/* ---- memory ---- */
static void stop(const char *why, unsigned a)
{
	static int said;

	if (said++ > 20)
		return;
	fprintf(stderr, "[%.2f s] %s %06x at %06x, sr %04x sp %06x\n", now / (double)HZ, why, a,
	       m68k_get_reg(0, M68K_REG_PPC), m68k_get_reg(0, M68K_REG_SR), m68k_get_reg(0, M68K_REG_SP));
}

/* a word of memory: while the beam draws a line, the screen has every other turn */
static void turn(void)
{
	unsigned at = bus % FRAME;

	if (at / 352 < 342 && at % 352 < 256)
		bus = (bus + 7) / 8 * 8 + 4;
	else
		bus += 4;
}

/* ---- the floppy drive: an 800K disk, locked ---- */
static unsigned char *disk;		/* its 1600 blocks */
static int disk_in, motor;
static int head, inward;		/* the track it's at, and which way the next step goes */
static unsigned char track[12 * 800];	/* that track as it passes, */
static int track_len, track_is = -1;	/* ... its length, and which it is */
static u64 taken;			/* the last byte read off it */
#define BYTE_TIME	128		/* cycles */

/* six bits as the eight a disk can hold */
static const unsigned char gcr[64] = {
	0x96, 0x97, 0x9a, 0x9b, 0x9d, 0x9e, 0x9f, 0xa6, 0xa7, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb2, 0xb3,
	0xb4, 0xb5, 0xb6, 0xb7, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 0xcb, 0xcd, 0xce, 0xcf, 0xd3,
	0xd6, 0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf, 0xe5, 0xe6, 0xe7, 0xe9, 0xea, 0xeb, 0xec,
	0xed, 0xee, 0xef, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff
};

/* a side of a track as it passes the head, in Apple's format */
static void lay_track(int t, int side)
{
	int ns = 12 - t / 16, first = 0, i, k, at = 0, order[12];
	unsigned char *p = track;

	if (track_is == t * 2 + side)
		return;
	track_is = t * 2 + side;
	for (i = 0; i < t; i++)
		first += 2 * (12 - i / 16);
	first += side * ns;
	for (i = 0; i < ns; i++) {	/* (every other one: 0, 6, 1, 7...) */
		order[at] = i;
		at += 2;
		if (at >= ns)
			at = 1;
	}
	for (i = 0; i < ns; i++) {
		int sec = order[i], sb = (t >> 6 & 1) | (side ? 0x20 : 0), j;
		const unsigned char *d = disk + (first + sec) * 512;
		unsigned ca = 0, cb = 0, cc = 0;

		for (k = 0; k < 40; k++)
			*p++ = 0xff;
		*p++ = 0xd5, *p++ = 0xaa, *p++ = 0x96;
		*p++ = gcr[t & 63], *p++ = gcr[sec], *p++ = gcr[sb], *p++ = gcr[0x22];
		*p++ = gcr[(t ^ sec ^ sb ^ 0x22) & 63];
		*p++ = 0xde, *p++ = 0xaa;
		for (k = 0; k < 7; k++)
			*p++ = 0xff;
		*p++ = 0xd5, *p++ = 0xaa, *p++ = 0xad, *p++ = gcr[sec];
		for (j = k = 0; k < 175; k++, j += 3) {
			unsigned va = j < 12 ? 0 : d[j - 12], vb = j + 1 < 12 ? 0 : d[j - 11];
			unsigned vc = k == 174 || j + 2 < 12 ? 0 : d[j - 10], sa, sb2;

			cc = (cc << 1 | cc >> 7) & 255;
			sa = ca + va + (cc & 1);
			ca = sa & 255;
			va ^= cc;
			sb2 = cb + vb + (sa >> 8);
			cb = sb2 & 255;
			vb ^= ca;
			if (k != 174)
				cc = (cc + vc + (sb2 >> 8)) & 255;
			vc ^= cb;
			*p++ = gcr[(va >> 2 & 0x30) | (vb >> 4 & 12) | (vc >> 6 & 3)];
			*p++ = gcr[va & 63], *p++ = gcr[vb & 63];
			if (k != 174)
				*p++ = gcr[vc & 63];
		}
		*p++ = gcr[(ca >> 2 & 0x30) | (cb >> 4 & 12) | (cc >> 6 & 3)];
		*p++ = gcr[ca & 63], *p++ = gcr[cb & 63], *p++ = gcr[cc & 63];
		*p++ = 0xde, *p++ = 0xaa, *p++ = 0xff;
	}
	track_len = p - track;
}

/* what the drive answers on its one line, by what it is asked (r) */
static int drive_says(int r)
{
	switch (r) {
	case 0x02: return !disk_in;
	case 0x05: return 0;		/* not a SuperDrive */
	case 0x06: return 0;		/* locked */
	case 0x08: return !motor;
	case 0x0a: return head != 0;
	case 0x0b: return !motor;
	case 0x0d: return 0;		/* here */
	}
	return 1;
}

/* ... and what it does when told */
static void drive_does(int r)
{
	switch (r) {
	case 0: inward = 1; break;
	case 1: inward = 0; break;
	case 4: head += inward ? 1 : -1; head = head < 0 ? 0 : head > 79 ? 79 : head; break;
	case 8: motor = 1; break;
	case 9: motor = 0; break;
	case 13: disk_in = motor = 0; break;
	}
}

/* the floppy chip: each address turns one of its eight lines on or off, and reading gives the drive's
 * answer or the next byte off the disk */
static unsigned iwm(unsigned a)
{
	static unsigned lines;		/* CA0 CA1 CA2 strobe, motor, outside, Q6, Q7 */
	int n = a >> 9 & 15, was = lines, r;
	u64 at;

	lines = n & 1 ? lines | 1 << (n >> 1) : lines & ~(1 << (n >> 1));
	r = (lines >> 2 & 1) | (ora & 0x20 ? 2 : 0) | (lines & 1) << 2 | (lines & 2) << 2;
	if (!disk || lines & 0x20 || !(lines & 0x10))	/* (no such drive) */
		return (lines & 0xc0) == 0x40 ? 0x9f : 0xff;
	if (lines & 8 && !(was & 8))
		drive_does(r);
	if ((lines & 0xc0) == 0x40)
		return drive_says(r) << 7 | 0x1f;
	if (lines & 0xc0 || !motor || !disk_in)
		return 0;
	lay_track(head, ora & 0x20 ? 1 : 0);
	at = bus / BYTE_TIME;
	if (at == taken)
		return 0;
	taken = at;
	return track[at % track_len];
}

/* ---- the SCSI chip, and a hard disk at ID 0 (the kernel's asm/macplus_scsi.h) ---- */
static unsigned char *hard;		/* the disk, all of it, or 0 */
static size_t hard_size;
static unsigned char s_out, s_icr, s_mode, s_tcr;	/* the chip's registers */
static enum { FREE = -1, DATA_OUT, DATA_IN, COMMAND, STATUS, MSG_IN = 7 } s_phase = FREE;
static unsigned char s_cmd[10], s_buf[64], s_status, *s_at;	/* (s_at: the next byte to cross) */
static size_t s_left;			/* how many are left to */
static unsigned s_got;			/* how much of the command has come */

static void s_ask(void)			/* a whole command's here */
{
	unsigned long at = 0, n = 0;
	int c = s_cmd[0];

	s_phase = STATUS, s_status = 0;
	if (c == 0x08 || c == 0x0a)
		at = (s_cmd[1] & 31) << 16 | s_cmd[2] << 8 | s_cmd[3], n = s_cmd[4] ? s_cmd[4] : 256;
	else if (c == 0x28 || c == 0x2a)
		at = (unsigned long)s_cmd[2] << 24 | s_cmd[3] << 16 | s_cmd[4] << 8 | s_cmd[5], n = s_cmd[7] << 8 | s_cmd[8];
	else if (c == 0x12) {
		memset(s_buf, 0, sizeof s_buf);
		s_buf[2] = 1, s_buf[4] = 31;
		memcpy(s_buf + 8, "STAND-INHARD DISK       1.0 ", 28);
		s_at = s_buf, s_left = s_cmd[4] < 36 ? s_cmd[4] : 36;
		if (s_left)
			s_phase = DATA_IN;
		return;
	} else if (c) {
		s_status = 2;
		return;
	}
	if ((at + n) * 512 > hard_size)
		s_status = 2;
	else if (n)
		s_at = hard + at * 512, s_left = n * 512, s_phase = c & 2 ? DATA_OUT : DATA_IN;
}

/* the byte on the SCSI bus now */
static unsigned s_says(void)
{
	return s_phase == STATUS ? s_status : s_phase == DATA_IN ? *s_at : 0;
}

static void s_next(void)		/* a byte has gone across */
{
	switch (s_phase) {
	case COMMAND:
		s_cmd[s_got++] = s_out;
		if (s_got == (s_cmd[0] < 0x20 ? 6 : 10))
			s_ask();
		break;
	case DATA_OUT:
		*s_at = s_out;	/* fall through */
	case DATA_IN:
		s_at++;
		if (!--s_left)
			s_phase = STATUS;
		break;
	case STATUS: s_phase = MSG_IN; break;
	default: s_phase = FREE;
	}
}

/* the chip, register by register; 0x200 and up is its fast way for data */
static unsigned scsi_read(unsigned a)
{
	unsigned v;

	if (a & 0x200) {
		v = s_says();
		if (s_mode & 2 && s_phase == DATA_IN)
			s_next();
		return v;
	}
	switch (a >> 4 & 7) {
	case 0: return s_says();
	case 1: return s_icr | (s_mode & 1 ? 0x40 : 0);
	case 2: return s_mode;
	case 3: return s_tcr;
	case 4:
		v = (s_icr & 4 ? 2 : 0) | (s_icr & 8 ? 0x40 : 0);
		if (s_phase != FREE)
			v |= 0x40 | (s_icr & 0x14 ? 0 : 0x20) | s_phase << 2;
		return v;
	case 5:
		v = s_phase == (int)(s_tcr & 7) ? 8 : 0;
		return v && s_mode & 2 ? v | 0x40 : v;
	}
	return 0;
}

static void scsi_write(unsigned a, unsigned v)
{
	unsigned was = s_icr;

	if (a & 0x200) {
		s_out = v;
		if (s_mode & 2 && s_phase == DATA_OUT)
			s_next();
		return;
	}
	switch (a >> 4 & 7) {
	case 0: s_out = v; break;
	case 1:
		s_icr = v;
		if (v & 0x80)
			s_phase = FREE;
		else if (s_phase == FREE && hard && (v & 0x0d) == 5 && s_out & 1)
			s_phase = COMMAND, s_got = 0;
		else if (was & 0x10 && !(v & 0x10) && s_phase != FREE)
			s_next();	/* (the byte's taken as the Mac lets go) */
		break;
	case 2: s_mode = v; break;
	case 3: s_tcr = v; break;
	}
}

/* What the 68000 reads and writes: Musashi calls these. Memory up to 4 MB, the ROM's version word,
 * and the chips, each at the addresses the Mac has it at. A word at an odd address stops a real
 * 68000, so that's reported. */
unsigned m68k_read_memory_8(unsigned a)
{
	a &= 0xffffff;
	if (a < TOP)
		return turn(), ram[a];
	if (a < 0x500000)
		return a == 0x400009 ? 0x75 : 0;
	if (a >= 0x580000 && a < 0x600000)
		return scsi_read(a);
	if (a >= 0xe80000 && a < 0xf00000)
		return via_read(a >> 9 & 15);
	if (a >= 0x900000 && a < 0xa00000)
		return scc_read(a & 6);
	if (a >= 0xd00000 && a < 0xe00000)
		return iwm(a);
	return 0;
}

unsigned m68k_read_memory_16(unsigned a)
{
	a &= 0xffffff;
	if (a & 1)
		stop("a word read at odd", a);
	if (a < TOP)
		return turn(), ram[a] << 8 | ram[a + 1];
	return m68k_read_memory_8(a) << 8 | m68k_read_memory_8(a + 1);
}

unsigned m68k_read_memory_32(unsigned a) { unsigned h = m68k_read_memory_16(a); return h << 16 | m68k_read_memory_16(a + 2); }

void m68k_write_memory_8(unsigned a, unsigned v)
{
	a &= 0xffffff;
	v &= 255;
	if (a < TOP)
		turn(), ram[a] = v;
	else if (a >= 0xe80000 && a < 0xf00000)
		via_write(a >> 9 & 15, v);
	else if (a >= 0x580000 && a < 0x600000)
		scsi_write(a, v);
	else if (a >= 0xb00000 && a < 0xc00000)
		scc_write(a & 6, v);
	else if (a >= 0xd00000 && a < 0xe00000)
		iwm(a);
}

void m68k_write_memory_16(unsigned a, unsigned v)
{
	a &= 0xffffff;
	if (a & 1)
		stop("a word written at odd", a);
	if (a < TOP)
		turn(), ram[a] = v >> 8, ram[a + 1] = v;
	else
		m68k_write_memory_8(a, v >> 8), m68k_write_memory_8(a + 1, v);
}

void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v); }
unsigned m68k_read_disassembler_16(unsigned a) { a &= 0xffffff; return a < TOP - 1 ? ram[a] << 8 | ram[a + 1] : 0; }
unsigned m68k_read_disassembler_32(unsigned a) { return m68k_read_disassembler_16(a) << 16 | m68k_read_disassembler_16(a + 2); }

/* ---- what the person does ---- */
static const struct { const char *name; int mac; } names[] = {
	{ "UP", 0x4d }, { "DOWN", 0x48 }, { "LEFT", 0x46 }, { "RIGHT", 0x42 }, { "SPACE", 0x31 }, { "RETURN", 0x24 },
	{ "COMMAND", 0x37 }, { "OPTION", 0x3a }, { "SHIFT", 0x38 }, { "TAB", 0x30 }, { 0, 0 }
};
/* each key's number on a Mac is its letter's place here */
static const char letters[] = "asdfhgzxcv\001bqweryt123465=97-80]ou[ip\nlj'k;\\,/nm.\t `";
static struct what { u64 at; int kind, a, b; } todo[20000];	/* 1 key down, 2 up, 3 move, 4 button, 5 the floppy goes in */
static int ntodo;
static struct { u64 at; char name[40]; } marks[100];
static int nmarks;

/* something to do, at that time */
static void will(u64 at, int kind, int a, int b)
{
	todo[ntodo].at = at, todo[ntodo].kind = kind, todo[ntodo].a = a, todo[ntodo++].b = b;
}

/* a letter's key, or -1 */
static int letter(int c)
{
	const char *p = strchr(letters, c);

	return p && c ? (int)(p - letters) : -1;
}

/* for qsort: in order of time, and as written for two at once */
static int by_time(const void *x, const void *y)
{
	const struct what *a = x, *b = y;

	return a->at < b->at ? -1 : a->at > b->at ? 1 : a < b ? -1 : 1;
}

/* the whole script, turned into todo and marks */
static void script(const char *name)
{
	char line[300], what[20], rest[260];
	FILE *f = fopen(name, "r");
	int i, n;

	while (f && fgets(line, sizeof line, f)) {
		double t, held = .1;
		u64 at;

		rest[0] = 0;
		if (sscanf(line, "%lf %19s %259[^\n]", &t, what, rest) < 2)
			continue;
		at = t * HZ;
		if (!strcmp(what, "key")) {
			char k[20] = "";
			int mac = -1;

			sscanf(rest, "%19s %lf", k, &held);
			for (i = 0; names[i].name; i++)
				if (!strcmp(k, names[i].name))
					mac = names[i].mac;
			if (mac < 0)
				mac = letter(k[0] | 32);
			if (mac >= 0)
				will(at, 1, mac, 0), will(at + held * HZ, 2, mac, 0);
		} else if (!strcmp(what, "type")) {
			for (i = n = 0; rest[i]; i++) {
				int c = rest[i], mac;

				if (c == '\\' && rest[i + 1] == 'n')
					c = '\n', i++;
				mac = letter(c);
				if (mac >= 0)
					will(at + n * (u64)(HZ / 5), 1, mac, 0), will(at + n * (u64)(HZ / 5) + HZ / 12, 2, mac, 0), n++;
			}
		} else if (!strcmp(what, "move")) {
			int x = 0, y = 0;

			sscanf(rest, "%d %d", &x, &y);
			will(at, 3, x, y);
		} else if (!strcmp(what, "click") || !strcmp(what, "dbl"))
			for (i = 0; i < (what[0] == 'd' ? 2 : 1); i++)
				will(at + i * (u64)(HZ / 4), 4, 1, 0), will(at + i * (u64)(HZ / 4) + HZ / 10, 4, 0, 0);
		else if (!strcmp(what, "down") || !strcmp(what, "up"))
			will(at, 4, what[0] == 'd', 0);
		else if (!strcmp(what, "disk"))
			will(at, 5, 0, 0), disk_in = 0;
		else if (!strcmp(what, "mark"))
			marks[nmarks].at = at, snprintf(marks[nmarks++].name, 40, "%s", rest);
	}
	if (f)
		fclose(f);
	else
		perror(name);
	qsort(todo, ntodo, sizeof todo[0], by_time);
}

/* whatever is due by now (asked at each blank) */
static void do_now(void)
{
	static int next;

	for (; next < ntodo && todo[next].at <= now; next++) {
		struct what *w = &todo[next];

		if (w->kind <= 2)
			key(w->a, w->kind == 2);
		else if (w->kind == 3) {	/* (as Snow does: the low memory Mac OS uses) */
			ram[0x828] = w->b >> 8, ram[0x829] = w->b, ram[0x82a] = w->a >> 8, ram[0x82b] = w->a;
			ram[0x8ce] = 0xff;
		} else
			button_down = w->kind == 4 ? w->a : button_down, disk_in |= w->kind == 5;
	}
}

/* the page that shows, as a file */
static void picture(const char *dir, unsigned n)
{
	char name[300];
	FILE *f;

	snprintf(name, sizeof name, "%s/f%06u.pbm", dir, n);
	f = fopen(name, "wb");
	if (!f)
		return;
	fprintf(f, "P4\n512 342\n");
	fwrite(ram + TOP - (ora & 0x40 ? 0x5900 : 0xd900), 1, 64 * 342, f);
	fclose(f);
}

/* the frame rate since a mark */
static void tell(const char *name, u64 n, double secs)
{
	int i;

	fprintf(stderr, "%s: %.1f frames a second; up for 1, 2, 3, 4, 5 and more blanks:", name, n / secs);
	for (i = 1; i < 7; i++)
		fprintf(stderr, " %u", lasted[i]);
	fputc('\n', stderr);
}

/* ---- starting from a floppy ---- */
/* A disk in IMAGE.bin's place is started as the ROM does: its first two blocks
 * in memory, and run. Nugget's loader calls the ROM for three things only, which
 * are done here: reading the disk, writing it (locked), and the drive (all well). */
#define TRAP	0x400			/* where the calls go; nothing is there */
static int booting;			/* the loader's running, not Nugget yet */
static u64 loading_to;			/* when the read it's waiting for is done */

/* n bytes of memory as a number, high byte first */
static unsigned be(unsigned a, int n)
{
	unsigned x = 0;

	while (n--)
		x = x << 8 | ram[a++ & (TOP - 1)];
	return x;
}

/* ... and a number into n bytes */
static void put(unsigned a, int n, unsigned x)
{
	while (n--)
		ram[(a + n) & (TOP - 1)] = x, x >>= 8;
}

/* the disk's first two blocks in memory and ready to run, with the few things in low memory its loader
 * looks at */
static void start_from(void)
{
	memcpy(ram + 0x200000, disk, 1024);
	put(0x28, 4, TRAP);
	put(0x824, 4, 0x3fa700);	/* ScrnBase */
	put(0x210, 2, 1);		/* BootDrive */
	put(0xb34, 2, -5);		/* BtDskRfn: .Sony */
	put(0, 4, 0x1ff000);
	put(4, 4, 0x200002);
	booting = 1;
}

/* the loader called the ROM: does what it asked, and sets things up to return from it */
static void rom_call(void)
{
	unsigned sp = m68k_get_reg(0, M68K_REG_SP), pc = be(sp + 2, 4), what = be(pc, 2);
	unsigned pb = m68k_get_reg(0, M68K_REG_A0), to = be(pb + 32, 4), n = be(pb + 36, 4), from = be(pb + 46, 4);
	int err = 0;

	if (what == 0xa002) {
		if (from + n > 1600 * 512 || (to & (TOP - 1)) + n > TOP)
			err = -50;
		else {
			memcpy(ram + to, disk + from, n);
			put(pb + 40, 4, n);
			/* (a guess: 25 KB a second, as an 800K drive manages at best) */
			loading_to = now + (u64)n * HZ / 25000;
		}
	} else if (what == 0xa003)
		err = -44;
	else if (what != 0xa004)
		fprintf(stderr, "the loader called the ROM: %04x at %06x\n", what, pc), err = -50;
	put(pb + 16, 2, err);
	put(sp + 2, 4, pc + 2);
	m68k_set_reg(M68K_REG_D0, err);
	m68k_set_reg(M68K_REG_PC, TRAP + 2);
	put(TRAP + 2, 2, 0x4e73);	/* rte */
}

/* sets the Mac up as the options say, and then runs it an instruction at a time: what the 68000 takes,
 * the wait for memory, the blank when it's due, and the chips */
int main(int c, char **v)
{
	const char *dir = 0;
	double from = 0;
	unsigned every = 60;
	u64 end, next_blank = 342 * 352, mark_at = 0, mark_flips = 0;
	int i, mark = 0;
	size_t n;
	u64 *prof = 0;			/* cycles at each address */
	double prof_from = 0;
	const char *hard_name = 0;
	FILE *f;

	if (c < 3 || !(f = fopen(v[1], "rb")))
		return fprintf(stderr, "plus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM]\n"), 1;
	n = fread(ram + 0x1000, 1, TOP - 0x10000, f);
	fclose(f);
	end = atof(v[2]) * HZ;
	disk_in = 1;
	for (i = 3; i + 1 < c; i += 2)
		switch (v[i][1]) {
		case 's': script(v[i + 1]); break;
		case 'o': dir = v[i + 1]; break;
		case 'e': every = atoi(v[i + 1]); break;
		case 'd':
			disk = calloc(1600, 512);
			f = fopen(v[i + 1], "rb");
			if (!f || fread(disk, 512, 1600, f) != 1600)
				return fprintf(stderr, "%s: not an 800K disk\n", v[i + 1]), 1;
			fclose(f);
			break;
		case 'h':
			hard_name = v[i + 1];
			f = fopen(hard_name, "rb");
			hard = malloc(HARD_MOST);
			hard_size = f ? fread(hard, 1, HARD_MOST, f) : 0;
			if (!hard_size)
				return fprintf(stderr, "%s: no hard disk\n", hard_name), 1;
			fclose(f);
			/* (the loader's header: started from the disk at ID 0) */
			memcpy(ram + 0x3c0000, "MacPlusLinuxBoot", 16);
			ram[0x3c001a] = 0xff, ram[0x3c001b] = -33 & 255;
			break;
		case 'f': from = atof(v[i + 1]); break;
		}
	ram[0x109] = 0x40;		/* MemTop, as the ROM leaves it: 4 MB */
	ram[2] = 0x3f, ram[6] = 0x10;	/* (the stack; start at 0x1000) */
	if (n == 1600 * 512 && ram[0x1000] == 'L' && ram[0x1001] == 'K') {
		disk = calloc(1600, 512);
		memcpy(disk, ram + 0x1000, n);
		memset(ram + 0x1000, 0, n);
		start_from();
	}
	if (getenv("PROF")) {
		prof = calloc(TOP / 2, sizeof *prof);
		prof_from = getenv("PROFFROM") ? atof(getenv("PROFFROM")) : 0;
	}
	m68k_init();
	m68k_set_cpu_type(M68K_CPU_TYPE_68000);
	m68k_pulse_reset();
	fprintf(stderr, "%zu bytes at 0x1000\n", n);
	while (now < end && !stopping) {
		unsigned pc = m68k_get_reg(0, M68K_REG_PC);
		u64 t, was = now;

		if (booting && pc == TRAP)
			rom_call();
		else if (pc == 0x1000)
			booting = 0;		/* (Nugget, from here) */
		bus = now;
		t = now < loading_to ? 200 : m68k_execute(1);	/* (the ROM waits for the disk) */
		now += t;
		if (bus > now)
			stalls += bus - now, now = bus;
		if (prof && pc < TOP && now >= prof_from * HZ)
			prof[pc >> 1] += now - was;
		if (now >= next_blank) {
			next_blank += FRAME;
			ifr |= 2;
			blanks++;
			if (booting)
				put(0x16a, 4, blanks);	/* Ticks */
			do_now();
			if (dir && blanks % every == 0 && now >= from * HZ)
				picture(dir, blanks);
			if (mark < nmarks && now >= marks[mark].at) {
				if (mark)
					tell(marks[mark - 1].name, flips - mark_flips, (now - mark_at) / (double)HZ);
				mark_at = now, mark_flips = flips, mark++;
				memset(lasted, 0, sizeof lasted);
			}
		}
		via_run();
		scc_run();
		m68k_set_irq((ifr & ier & 0x7f ? 1 : 0) | ((scc[0].ip || scc[1].ip) && wr9 & 8 ? 2 : 0));
	}
	if (hard && (f = fopen(hard_name, "wb"))) {
		fwrite(hard, 1, hard_size, f);
		fclose(f);
	}
	if (prof && (f = fopen(getenv("PROF"), "w"))) {
		for (i = 0; i < TOP / 2; i++)
			if (prof[i])
				fprintf(f, "%x %llu\n", i * 2, prof[i]);
		fclose(f);
	}
	if (mark)
		tell(marks[mark - 1].name, flips - mark_flips, (now - mark_at) / (double)HZ);
	fprintf(stderr, "%.1f s, %llu flips, %.0f%% of the time waiting for memory, pc %06x sr %04x\n", now / (double)HZ, flips,
		100. * stalls / now, m68k_get_reg(0, M68K_REG_PC), m68k_get_reg(0, M68K_REG_SR));
	return 0;
}
