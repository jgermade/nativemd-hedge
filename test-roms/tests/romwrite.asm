; romwrite - writes to ROM with no mapper (contract section 3): no effect expected.
; Word, byte and long writes into the cartridge ROM, each read back.
	include "common/start.asm"

Test:
	move.w	(RomWord).l,d0
	CHECK	d0,$1234			; value before any write
	move.w	#$5678,(RomWord).l		; word write
	move.w	(RomWord).l,d0
	CHECK	d0,$1234
	move.b	#$9A,(RomWord+1).l		; byte write, odd address
	move.w	(RomWord).l,d0
	CHECK	d0,$1234
	move.b	#$9A,(RomWord).l		; byte write, even address
	move.w	(RomWord).l,d0
	CHECK	d0,$1234
	move.l	#$11223344,(RomLong).l		; long write
	move.l	(RomLong).l,d0
	CHECK	d0,$BABE
	swap	d0
	CHECK	d0,$CAFE
	rts

RomWord:	dc.w $1234
RomLong:	dc.l $CAFEBABE

	include "common/end.asm"
