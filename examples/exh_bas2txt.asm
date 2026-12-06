; Copy the BASIC program into the TEXT area: BAS2TXT (BDA5h), the BASIC
; command of the TEXT-mode menu.  No inputs.  Each line is detokenised and
; stored as a TEXT line [number hi][number lo][len][ASCII text...0Dh] (len
; counts the 0Dh); 1Fh hi lo line references become ASCII ("GOTO 10").
; The old TEXT area is REPLACED; the BASIC program is kept.
; Out: Cy = 0, A = 0, Z = 1.  Destroys AF BC DE HL IX IY.
; Works through OPENGAP/CLOSEGAP, so open files are closed.  When the free
; memory runs out it asks "BASIC DELETE OK? (Y)" on row 5 (see
; exh_txtfull.asm for the same question in TXT2BAS).
; Here: 10 A=5 / 20 PRINT A / 30 GOTO 10 and an old TEXT line 5 "OLD".
; Result: TEXT area 2019h-2037h, BASIC program moved up to 2038h-2050h.
; @setup w 2019 FF 0005 04 4F4C440D FF FF 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 7973 19202120
; @setup w 79E1 22203A20
; @expect mem 2019 FF 000A04 413D350D 001408 5052494E5420410D 001E08 474F544F2031300D FF
; @expect mem 7973 19203720
; @expect mem 79E1 38205020
; @expect mem 2038 FF 000A04413D350D
; @expect reg cy 0
; @expect reg a 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        jp      BAS2TXT
