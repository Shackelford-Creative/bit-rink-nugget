/* SPDX-License-Identifier: GPL-2.0-only */
/* (for the tests, which run where there's no Linux) */
#define FBIOGET_FSCREENINFO	0x4602
struct fb_fix_screeninfo { unsigned long smem_start; };
