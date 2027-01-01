/* SPDX-License-Identifier: GPL-2.0-only */
/* (Nugget Linux's app library, as far as plat_mac.c uses it, for the tests) */
enum { NUG_REDRAWS = 1, NUG_DIRECT = 2, NUG_NOPOINTER = 4 };
enum { NUG_CLOSED = 1, NUG_OTHER };
struct nug_event { int type; };
int nug_init(void);
void nug_about(const char *text);
int nug_window(int w, int h, int flags, const char *title);
int nug_fullscreen(int on);
int nug_event(struct nug_event *e, int ms);
void nug_tone(int hz, int ms);
int nug_disk(const char *req, void (*k)(const char *line, void *ctx), void *ctx);
