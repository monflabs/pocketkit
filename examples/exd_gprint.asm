; GPRINT-style output at any pixel position: bank 0Eh vector 0E:FFA3h draws
; one 8-dot column A at x = GCURX (79DBh), with its LOWEST dot on y = GCURY
; (79DDh), and then increments GCURX. Bit 0 is the top dot (y = GCURY-7).
; GMODE (777Fh) decides how it combines: 0 = replace the 8 dots (what the
; GPRINT statement uses), 1 = OR, 2 = XOR. Unlike GPF, x and y need not
; be multiples of 6 or 8. Parts outside the screen are clipped.
; Pattern from the manual: GPRINT 16;40;18;253;18;40;16 at GCURSOR(30,20).
; @expect mem 79DB 2500
; @expect pixel 30 17 1
; @expect pixel 30 16 0
; @expect pixel 33 13 1
; @expect pixel 33 20 1
; @expect pixel 33 14 0
; @expect pixel 36 17 1
; @expect pixel 37 17 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      hl, 30
        ld      (GCURX), hl     ; like GCURSOR(30,20)
        ld      hl, 20
        ld      (GCURY), hl
        xor     a
        ld      (GMODE), a      ; replace, like GPRINT

        ld      hl, shape
        ld      b, 7
loop:   ld      a, (hl)
        push    hl
        push    bc
        call    gprcol          ; draw A, GCURX + 1
        pop     bc
        pop     hl
        inc     hl
        djnz    loop
        ret

gprcol: FSTUB   V_GPRCOL

shape:  defb    16, 40, 18, 253, 18, 40, 16
