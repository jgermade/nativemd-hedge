; tas - TAS on the Mega Drive (contract section 3): the read happens, the write-back does
; not reach memory; the flags come from the value read.
	include "common/start.asm"

Test:
	lea	($FF1000).l,a0
	move.b	#$05,(a0)
	tas	(a0)
	move.w	sr,d1
	andi.w	#$000C,d1			; N, Z
	moveq	#0,d0
	move.b	(a0),d0
	CHECK	d0,$0005			; unchanged (no write-back)
	CHECK	d1,$0000			; $05: not negative, not zero
	move.b	#$00,(a0)
	tas	(a0)
	move.w	sr,d1
	andi.w	#$000C,d1
	moveq	#0,d0
	move.b	(a0),d0
	CHECK	d0,$0000
	CHECK	d1,$0004			; zero
	move.b	#$85,(a0)
	tas	(a0)
	move.w	sr,d1
	andi.w	#$000C,d1
	moveq	#0,d0
	move.b	(a0),d0
	CHECK	d0,$0085
	CHECK	d1,$0008			; negative
	rts

	include "common/end.asm"
