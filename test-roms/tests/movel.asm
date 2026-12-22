; movel - order of the two word writes of MOVE.L to memory (contract section 3): high word
; first, except to -(An), low word first. Seen through the VDP control port: the long value
; is two register writes to the auto-increment register ($8F04, $8F06); the one written last
; stays. Two data words are then written from VRAM $0000: the second lands at $0006 only if
; the increment is 6, i.e. if the words arrived in the expected order.
	include "common/start.asm"

; clear VRAM $0000-$000F
PROBE	macro
	move.w	#$4000,(a4)
	move.w	#$0000,(a4)
	rept 8
	move.w	#0,(a6)
	endm
	endm
; write two words from VRAM 0 with the increment just set, then read VRAM $0006
RESULT	macro expected
	move.w	#$4000,(a4)
	move.w	#$0000,(a4)
	move.w	#$1111,(a6)
	move.w	#$2222,(a6)
	move.w	#$8F02,(a4)			; increment back to 2
	move.w	#$0006,(a4)			; VRAM read $0006
	move.w	#$0000,(a4)
	move.w	(a6),d0
	CHECK	d0,expected
	endm

Test:
	PROBE
	move.l	#$8F048F06,(a4)			; (An)
	RESULT	$2222
	PROBE
	move.l	#$8F048F06,d1			; register source
	move.l	d1,(a4)
	RESULT	$2222
	PROBE
	move.l	#$8F048F06,4(a6)		; d16(An)
	RESULT	$2222
	PROBE
	move.l	#$8F048F06,(VDP_CTRL).l		; absolute long
	RESULT	$2222
	PROBE
	lea	(VDP_CTRL).l,a0
	move.l	#$8F048F06,(a0)+		; (An)+
	RESULT	$2222
	PROBE
	lea	(VDP_CTRL+4).l,a0
	move.l	#$8F068F04,-(a0)		; -(An): low word ($8F04) expected first
	RESULT	$2222
	PROBE					; control: the words by hand, other order:
	move.w	#$8F06,(a4)			; increment 4, so $0006 stays clear
	move.w	#$8F04,(a4)
	RESULT	$0000
	rts

	include "common/end.asm"
