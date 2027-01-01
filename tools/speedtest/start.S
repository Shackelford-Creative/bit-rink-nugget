/* SPDX-License-Identifier: GPL-2.0-only */
	.text
	.globl _start
_start:
	lea 0x80000,%sp
	jsr main
1:	bra 1b
