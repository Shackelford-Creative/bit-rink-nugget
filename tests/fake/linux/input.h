/* SPDX-License-Identifier: GPL-2.0-only */
/* (for the tests, which run where there's no Linux: Linux's own numbers) */
#include <sys/ioctl.h>
#define EV_KEY		1
#define EVIOCGRAB	_IOW('E', 0x90, int)
enum {
	KEY_ESC = 1, KEY_B = 48, KEY_M = 50, KEY_TAB = 15, KEY_X = 45, KEY_C = 46, KEY_Q = 16, KEY_T = 20, KEY_W = 17, KEY_P = 25, KEY_ENTER = 28, KEY_G = 34, KEY_A = 30, KEY_S = 31, KEY_D = 32,
	KEY_SPACE = 57, KEY_KPENTER = 96, KEY_UP = 103, KEY_LEFT = 105, KEY_RIGHT = 106, KEY_DOWN = 108, KEY_MAX = 0x2ff
};
struct input_event { long sec, usec; unsigned short type, code; int value; };
