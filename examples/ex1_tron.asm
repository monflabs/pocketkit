; TRON and TROFF statement handlers (01:FFBE, 01:FFC1) called from machine code.
; TRON sets bit 2 of RUNFLAGS (7F36h), the trace flag the interpreter tests
; after each statement; TROFF clears it. Neither looks at IX (no argument
; check) and only HL and the flag bit change; Cy is not touched.
; @expect mem 1F00 04 00
; @expect mem 7F36 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_TRONST
        ld      a, (RUNFLAGS)
        and     04h
        ld      (1F00h), a              ; 04 = trace on
        FAR     V_TROFFST
        ld      a, (RUNFLAGS)
        and     04h
        ld      (1F01h), a              ; 00
        ret
