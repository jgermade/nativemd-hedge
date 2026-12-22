; busword - word accesses to 8-bit devices (contract section 3): one device access; a read
; returns the byte on both halves (Z80 space: the even byte; I/O: the odd register), a
; write stores one byte (Z80 space: the high byte).
	include "common/start.asm"

Test:
	move.w	#$0100,($A11100).l		; Z80 bus request
	move.w	#$0100,($A11200).l		; Z80 out of reset
.wait:
	btst	#0,($A11100).l
	bne.s	.wait
	move.b	#$12,($A00000).l
	move.b	#$34,($A00001).l
	move.w	($A00000).l,d0			; word read, even address
	CHECK	d0,$1212
	moveq	#0,d0				; control: the odd byte is different
	move.b	($A00001).l,d0
	CHECK	d0,$0034
	move.b	#$AA,($A00010).l
	move.b	#$BB,($A00011).l
	move.w	#$5678,($A00010).l		; word write
	moveq	#0,d0
	move.b	($A00010).l,d0
	CHECK	d0,$0056
	move.b	($A00011).l,d0
	CHECK	d0,$00BB			; untouched
	move.w	#$0000,($A11100).l		; release the Z80 bus
	move.w	($A10000).l,d0			; version register, word read
	move.w	d0,d1				; the value depends on the machine: check only that
	lsr.w	#8,d1				; both halves are the same byte
	eor.b	d0,d1
	andi.w	#$00FF,d1
	CHECK	d1,$0000
	rts

	include "common/end.asm"
