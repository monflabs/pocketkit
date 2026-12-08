; Pixel access with LCDRDPIX (BC40h) and LCDWRBYT (BC46h). Both take
; HL = x (0-143) and DE = y (0-47) as 16-bit values.
; LCDRDPIX returns C = the LCD byte holding the pixel (8 dots of one column,
; bit 0 = top) and A = the bit mask for y; Cy = 1 if (x,y) is off screen.
; LCDWRBYT writes B to that byte (the low 3 bits of y are ignored) and does
; nothing off screen. Together they make a read-modify-write plot.
; Results: 0200h = POINT(10,20), 0201h = POINT(11,20), 0202h = Cy for x=200.
; @expect pixel 10 20 1
; @expect pixel 10 21 0
; @expect pixel 11 20 0
; @expect mem 0200 010001
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      hl, 10
        ld      de, 20
        call    plot            ; set pixel (10,20)

        ld      hl, 10
        ld      de, 20
        call    point
        ld      (0200h), a      ; 1
        ld      hl, 11
        ld      de, 20
        call    point
        ld      (0201h), a      ; 0
        ld      hl, 200         ; off screen
        ld      de, 0
        call    LCDRDPIX
        ld      a, 0
        rla                     ; A = Cy
        ld      (0202h), a      ; 1
        ret

; plot: set pixel (HL,DE)
plot:   call    LCDRDPIX        ; C = byte, A = mask
        ret     c               ; off screen
        or      c
        ld      b, a
        jp      LCDWRBYT

; point: A = 1 if pixel (HL,DE) is set, else 0 (also 0 off screen)
point:  call    LCDRDPIX
        jr      c, p0
        and     c
        ret     z
        ld      a, 1
        ret
p0:     xor     a
        ret
