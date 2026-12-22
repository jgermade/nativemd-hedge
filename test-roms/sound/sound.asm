; sound - one second of each of several sounds, for comparing levels, pitch, timbre and
; envelopes between nativemd and other machines (nativemd docs/harness.md, "Sound checks";
; test-roms/sound.sh). Frames counted by polling the VDP's VBlank flag (no interrupts); the
; second N below starts at frame 60 N (60 Hz):
;   0  silence
;   1  FM channel 1: a sine at 440 Hz (algorithm 7, operator 4 only, TL 0), both speakers
;   2  PSG tone 0 at 440 Hz (period 254), full volume
;   3  PSG white noise (clock / 512), full volume
;   4  DAC: $C0 / $40 alternating every frame (a 30 Hz square, swing $80)
;   5  FM timbre: 220 Hz, algorithm 4, feedback 5, multipliers 2 / 1 / 3 / 1
;   6  FM envelope: 440 Hz, slower attack, decay to a sustain level, second decay; key off
;      after half a second, slow release
;   7  PSG chord: 440 Hz at attenuation 0, 554 Hz at 4 (8 dB), 659 Hz at 8 (16 dB)
;   8  PSG periodic noise (clock / 512), full volume
;   9  silence; then Test returns (start.asm writes 'NMDT')
	include "common/start.asm"

YM_A0	equ $A04000
YM_D0	equ $A04001
PSG	equ $C00011

; YM reg,value (part I), with the Z80 bus held
YM	macro reg,val
	move.b	#reg,(YM_A0).l
	move.b	#val,(YM_D0).l
	endm

; Wait d0 frames: the VBlank flag (status bit 3) going from 0 to 1, d0 times.
WaitFrames:
	subq.w	#1,d0
.frame:
.in:	btst	#3,1(a4)			; leave the current VBlank
	bne.s	.in
.out:	btst	#3,1(a4)			; until the next one starts
	beq.s	.out
	dbf	d0,.frame
	rts

Wait1s:
	move.w	#60,d0
	bra.s	WaitFrames

; Write the (register, value) byte pairs at a0 to the YM2612's part I, up to a register 0.
YMTable:
	move.b	(a0)+,d0
	beq.s	.done
	move.b	d0,(YM_A0).l
	move.b	(a0)+,(YM_D0).l
	bra.s	YMTable
.done:	rts

; PSG bytes at a0, up to a 0.
PSGTable:
	move.b	(a0)+,d0
	beq.s	.done
	move.b	d0,(PSG).l
	bra.s	PSGTable
.done:	rts

Test:
	move.w	#$8174,(a4)			; display on: VBlank reads 1 all along while it is off
	move.w	#$0100,($A11100).l		; Z80 bus, held to the end: the Z80 never runs
	move.w	#$0100,($A11200).l		; out of reset (in reset, the grant does not show)
.bus:	btst	#0,($A11100).l
	bne.s	.bus
	lea	PSGSilent(pc),a0
	bsr.w	PSGTable
	bsr.w	Wait1s				; 0: silence

	lea	FMSine(pc),a0			; 1: FM sine
	bsr.w	YMTable
	YM	$28,$F0
	bsr.w	Wait1s
	YM	$28,$00

	lea	PSGTone(pc),a0			; 2: PSG tone
	bsr.w	PSGTable
	bsr.w	Wait1s
	lea	PSGSilent(pc),a0
	bsr.w	PSGTable

	move.b	#$E4,(PSG).l			; 3: white noise, clock / 512
	move.b	#$F0,(PSG).l
	bsr.w	Wait1s
	move.b	#$FF,(PSG).l

	YM	$2B,$80				; 4: DAC on
	moveq	#30-1,d1
.dac:	YM	$2A,$C0
	moveq	#1,d0
	bsr.w	WaitFrames
	YM	$2A,$40
	moveq	#1,d0
	bsr.w	WaitFrames
	dbf	d1,.dac
	YM	$2A,$80
	YM	$2B,$00

	lea	FMTimbre(pc),a0			; 5: FM timbre
	bsr.w	YMTable
	YM	$28,$F0
	bsr.w	Wait1s
	YM	$28,$00

	lea	FMEnvelope(pc),a0		; 6: FM envelope
	bsr.w	YMTable
	YM	$28,$F0
	move.w	#30,d0
	bsr.w	WaitFrames
	YM	$28,$00
	move.w	#30,d0
	bsr.w	WaitFrames

	lea	PSGChord(pc),a0			; 7: PSG chord
	bsr.w	PSGTable
	bsr.w	Wait1s
	lea	PSGSilent(pc),a0
	bsr.w	PSGTable

	move.b	#$E0,(PSG).l			; 8: periodic noise, clock / 512
	move.b	#$F0,(PSG).l
	bsr.w	Wait1s
	move.b	#$FF,(PSG).l

	bsr.w	Wait1s				; 9: silence
	move.w	#$0000,($A11200).l		; back into reset, then release the bus
	move.w	#$0000,($A11100).l
	rts

PSGSilent:	dc.b $9F, $BF, $DF, $FF, 0
PSGTone:	dc.b $8E, $0F, $90, 0		; tone 0: period 254 ($0FE), full volume
PSGChord:	dc.b $8E, $0F, $90		; tone 0: 254 (440 Hz), attenuation 0
		dc.b $AA, $0C, $B4		; tone 1: 202 (554 Hz), 4
		dc.b $CA, $0A, $D8, 0		; tone 2: 170 (659 Hz), 8

; Channel 1's registers (part I), as (register, value) pairs. Operator registers go
; operator 1, 3, 2, 4 at +0, +4, +8, +C.
FMSine:
	dc.b $22,$00, $27,$00, $2B,$00		; LFO off, timers off, DAC off
	dc.b $B0,$07, $B4,$C0			; algorithm 7, both speakers
	dc.b $30,$01, $34,$01, $38,$01, $3C,$01	; MUL 1
	dc.b $40,$7F, $44,$7F, $48,$7F, $4C,$00	; TL: operator 4 only
	dc.b $50,$1F, $54,$1F, $58,$1F, $5C,$1F	; AR max
	dc.b $60,$00, $64,$00, $68,$00, $6C,$00	; D1R 0
	dc.b $70,$00, $74,$00, $78,$00, $7C,$00	; D2R 0
	dc.b $80,$0F, $84,$0F, $88,$0F, $8C,$0F	; D1L 0, RR 15
	dc.b $90,$00, $94,$00, $98,$00, $9C,$00	; no SSG-EG
	dc.b $A4,$24, $A0,$3B			; block 4, fnum 1083: 440 Hz
	dc.b 0
FMTimbre:
	dc.b $B0,$2C, $B4,$C0			; algorithm 4 (1 -> 2, 3 -> 4), feedback 5
	dc.b $30,$02, $34,$03, $38,$01, $3C,$01	; MUL 2, 3, 1, 1
	dc.b $40,$18, $44,$20, $48,$00, $4C,$08	; TL: modulators 24 and 32, carriers 0 and 8
	dc.b $50,$1F, $54,$1F, $58,$1F, $5C,$1F
	dc.b $60,$00, $64,$00, $68,$00, $6C,$00
	dc.b $70,$00, $74,$00, $78,$00, $7C,$00
	dc.b $80,$0F, $84,$0F, $88,$0F, $8C,$0F
	dc.b $A4,$1C, $A0,$3B			; block 3, fnum 1083: 220 Hz
	dc.b 0
FMEnvelope:
	dc.b $B0,$07, $B4,$C0
	dc.b $30,$01, $34,$01, $38,$01, $3C,$01
	dc.b $40,$7F, $44,$7F, $48,$7F, $4C,$00
	dc.b $5C,$0E				; AR 14
	dc.b $6C,$08				; D1R 8
	dc.b $7C,$03				; D2R 3
	dc.b $8C,$45				; D1L 4 (12 dB), RR 5
	dc.b $A4,$24, $A0,$3B			; 440 Hz
	dc.b 0
	align 2

	include "common/end.asm"
