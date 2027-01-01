/* SPDX-License-Identifier: GPL-2.0-only */
#include "../../src/game.h"
| (this section goes first in the program, where the simulator starts)
	.section .text.unlikely,"ax"
	.globl _start
_start:
	lea 0x40000,%sp
	clr.l -(%sp)
	clr.l -(%sp)		| (no arguments)
	jsr main
1:	bra 1b

| Long multiply and divide: Debian's own are for a 68020 and crash a 68000.
	.text
	.globl __mulsi3, __udivsi3, __divsi3, __modsi3
__mulsi3:
	move.w 4(%sp),%d0
	mulu 10(%sp),%d0
	move.w 6(%sp),%d1
	mulu 8(%sp),%d1
	add.w %d1,%d0
	swap %d0
	clr.w %d0
	move.w 6(%sp),%d1
	mulu 10(%sp),%d1
	add.l %d1,%d0
	rts
__udivsi3:
	move.l %d2,-(%sp)
	move.l 12(%sp),%d1
	move.l 8(%sp),%d0
	cmp.l #0x10000,%d1
	bcc 3f
	move.l %d0,%d2
	clr.w %d2
	swap %d2
	divu %d1,%d2
	move.w %d2,%d0
	swap %d0
	move.w 10(%sp),%d2
	divu %d1,%d2
	move.w %d2,%d0
	move.l (%sp)+,%d2
	rts
3:	move.l %d1,%d2
4:	lsr.l #1,%d1
	lsr.l #1,%d0
	cmp.l #0x10000,%d1
	bcc 4b
	divu %d1,%d0
	and.l #0xffff,%d0
	move.l (%sp)+,%d2
	rts
__divsi3:
	move.l %d3,-(%sp)
	moveq #0,%d3
	move.l 12(%sp),%d1
	bpl 5f
	neg.l %d1
	addq.w #1,%d3
5:	move.l 8(%sp),%d0
	bpl 6f
	neg.l %d0
	addq.w #1,%d3
6:	move.l %d1,-(%sp)
	move.l %d0,-(%sp)
	bsr.w __udivsi3
	addq.l #8,%sp
	btst #0,%d3
	beq 7f
	neg.l %d0
7:	move.l (%sp)+,%d3
	rts
__modsi3:
	move.l 8(%sp),-(%sp)
	move.l 8(%sp),-(%sp)
	bsr.w __divsi3
	addq.l #4,%sp
	move.l %d0,-(%sp)
	bsr.w __mulsi3		| (the divisor is still there, above it)
	addq.l #8,%sp
	move.l 4(%sp),%d1
	sub.l %d0,%d1
	move.l %d1,%d0
	rts

	.section .rodata
	.globl art_start, art_end
art_start:
	.incbin ART_FILE
art_end:
	.section .note.GNU-stack,"",@progbits
