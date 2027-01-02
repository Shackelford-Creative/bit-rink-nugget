/* SPDX-License-Identifier: GPL-2.0-only */
/* (Nugget Linux's app library, as far as plat_mac.c and plat_lisa.c use it, for the tests) */
#ifndef NUGAPP_H
#define NUGAPP_H
enum { NUG_REDRAWS = 1, NUG_DIRECT = 2, NUG_NOPOINTER = 4 };
enum { NUG_CLOSED = 1, NUG_OTHER, NUG_KEY, NUG_DOWN, NUG_EXPOSE };
enum { NUG_SYSTEM, NUG_TEXT_BLACK };
struct nug_event { int type, n; char key[32]; };
int nug_init(void);
void nug_about(const char *text);
int nug_window(int w, int h, int flags, const char *title);
int nug_window_at(int w, int h, int flags, const char *title, int x, int y);
void nug_place(int win, int x, int y);
int nug_direct(int win);
int nug_screen_x(int win);
unsigned char *nug_screen_at(int win, int x0, int y0, int x1, int y1, int *stride);
int nug_mods(void);
void nug_close(int win);
void nug_text(int win, int x, int y, int font, int color, const char *s, int n);
int nug_fullscreen(int on);
int nug_event(struct nug_event *e, int ms);
void nug_tone(int hz, int ms);
void nug_play(const char *tune);
int nug_disk(const char *req, void (*k)(const char *line, void *ctx), void *ctx);
#endif
