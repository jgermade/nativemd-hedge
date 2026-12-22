; Cartridge header ($100-$1FF). Generated layout: every field has its exact length.
	org $100
	dc.b "SEGA MEGA DRIVE "
	dc.b "(C)NMD  2026.NOV"
	dc.b "NATIVEMD TEST ROM                               "
	dc.b "NATIVEMD TEST ROM                               "
	dc.b "GM 00000000-00"
	dc.w 0					; checksum (not checked by the boot code)
	dc.b "J               "
	dc.l 0, RomEnd-1			; ROM
	dc.l $FF0000, $FFFFFF		; RAM
	dc.b "            "
	dc.b "            "
	dc.b "                                        "
	dc.b "JUE             "
