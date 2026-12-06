; Machine-code call with the expansion ROM mapped: 02:FEFB (CALLR, 02:FB39).
; This is the end of BASIC "CALL #R,address" (00:9555h: "#" then "R" = 52h):
; it saves IX in 79B5h, sets port 19h = (19h AND 0Fh) OR 40h (bit 6 maps the
; expansion ROM over 8000h-BFFFh), OUT 69h,2, and jumps to the address in
; (7F18h) with a return address on the stack. When the routine returns it
; writes port 19h = 02h (internal ROM back, bank 2) and SETBANK (BB4Ah) bank 2.
; The routine runs WITHOUT bank 0 on real hardware: it must not call IOCS
; entries or far-call stubs. rt850 does not emulate the expansion ROM, so
; only the control flow is tested here.
; Here: the routine stores AAh at 1F00h; IX = 1234h is saved in 79B5h.
; @expect out 19
; @expect mem 1F00 AA 34 12
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, target
        ld      (7F18h), hl
        ld      ix, 1234h
        FAR     V_CALLR
        ld      hl, (79B5h)
        ld      (1F01h), hl
        ret

target: ld      a, 0AAh         ; plain code only: bank 0 is not there
        ld      (1F00h), a
        ret
