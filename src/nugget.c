/* SPDX-License-Identifier: GPL-2.0-only */
/* nugget.c: the parts of plat.h that are the same on every Nugget Linux machine:
 * why the game can't start, and what it keeps from one time to the next */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include "nugapp.h"
#include "plat.h"
#include "game.h"
#include "nugget.h"

int win;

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
