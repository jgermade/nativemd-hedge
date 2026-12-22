; start.asm - common frame of every test ROM (assembled with AS, see README.md).
;
; Include it first; the test provides a `Test` subroutine that records its checks with the
; CHECK macro, then includes end.asm. After Test returns, the results are at $FF0000:
;   +0  'NMDT' (written last: present = the test finished)
;   +4  number of checks (word)
;   +6  number of checks whose observed value differs from the expected one (word)
;   +8  per check: observed word, expected word
; and the background colour is green when every check matched, red otherwise (for runs on
; hardware or a MiSTer, where RAM cannot be read).
;
; The expected values are the behaviour nativemd's contract (docs/contract.md) assumes.

	cpu 68000
	supmode on
	padding off

RESULTS		equ $FF0000
VDP_DATA	equ $C00000
VDP_CTRL	equ $C00004

; CHECK Dn,#expected: record the low word of Dn and the expected value; count a mismatch.
; Uses d5; preserves the other registers.
CHECK	macro reg,expected
	move.w	reg,(a5)+
	move.w	#expected,(a5)+
	addq.w	#1,d6
	move.w	reg,d5
	cmpi.w	#expected,d5
	sne	d5				; $FF when they differ
	andi.w	#1,d5
	add.w	d5,d7
	endm

	org 0
	dc.l $FFFE00, Start
	rept 26
	dc.l Error
	endm
	dc.l Ignore				; $70: level 4 (HINT)
	dc.l Error
	dc.l Ignore				; $78: level 6 (VINT)
	rept 33
	dc.l Error
	endm

	include "common/header.asm"

Error:
	move.w	#$2700,sr
	bra.s	Error
Ignore:
	rte

Start:
	move.w	#$2700,sr
	move.b	($A10001).l,d0			; TMSS: hardware version > 0 wants "SEGA"
	andi.b	#$0F,d0
	beq.s	.notmss
	move.l	#$53454741,($A14000).l
.notmss:
	lea	(RESULTS).l,a0			; clear RAM below the stack
	move.w	#$FE00/4-1,d0
.clear:
	move.l	#0,(a0)+
	dbf	d0,.clear
	lea	(VDP_CTRL).l,a4
	lea	(VDP_DATA).l,a6
	move.w	(a4),d0				; reset the control port's pending state
	move.w	#$8004,(a4)
	move.w	#$8134,(a4)			; display off, VINT on, mode 5
	move.w	#$8F02,(a4)			; auto-increment 2
	lea	(RESULTS+8).l,a5
	moveq	#0,d6				; checks
	moveq	#0,d7				; mismatches
	move.w	#$2000,sr
	bsr.w	Test
	move.w	#$2700,sr
	move.w	d6,(RESULTS+4).l
	move.w	d7,(RESULTS+6).l
	move.w	#$C000,(a4)			; CRAM write, colour 0
	move.w	#$0000,(a4)
	move.w	#$00E0,d0			; green
	tst.w	d7
	beq.s	.pass
	move.w	#$000E,d0			; red
.pass:
	move.w	d0,(a6)
	move.w	#$8174,(a4)			; display on
	move.l	#$4E4D4454,(RESULTS).l		; 'NMDT': finished
	move.w	#$2000,sr
.idle:
	bra.s	.idle
