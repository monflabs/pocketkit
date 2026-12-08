; BASIC statement handlers called with an ASCII argument text (IX = the byte
; before it, 0Dh at the end), through the GSTMT macro (g850mac.inc):
;   LINE (0,0)-(20,10),&HF0F0,B   a dashed box
;   LINE -(40,0),X                from the last point (20,10), XOR
;   LOCATE 3,2                    PRTCOL = 3, PRTROW = 2, PRTFLAGS bit 0 set
;   PAINT (5,5),7                 pattern 7 is out of range: Cy = 1, error 33h
; and CLS through its IOCS entry BDABh, whose IX must point at the byte
; before 0Dh (or ':'): it clears the screen, PRTCOL = PRTROW = 0,
; LASTROW = FFh and sets PRTFLAGS bit 0.
; 1F00h: PRTCOL, PRTROW, PRTFLAGS after LOCATE; 1F03h: Cy, error of PAINT;
; 1F05h: GLINEX, GLINEY after the second LINE (the new "last point");
; 1F09h: Cy and PRTFLAGS bit 0 after CLS. 1F10h-1F19h: the LCD bytes of
; pixels 0-9 of text row 0 before CLS (dashed edges: bit 0 = top row).
; @expect mem 1F00 030201 0133 28000000 00 01
; @expect mem 1F10 1F010101 00000000 0101
; @expect mem 7920 000000FF
; @expect pixel 0 0 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        GSTMT   V_LINEST, "(0,0)-(20,10),&HF0F0,B"
        GSTMT   V_LINEST, "-(40,0),X"
        xor     a
        ld      (PRTFLAGS), a   ; bit 0 clear before LOCATE
        GSTMT   V_LOCATEST, "3,2"
        ld      hl, (PRTCOL)
        ld      (1F00h), hl
        ld      a, (PRTFLAGS)
        and     1
        ld      (1F02h), a
        GSTMT   V_PAINTST, "(5,5),7"
        ld      a, 0
        rla                     ; Cy
        ld      (1F03h), a
        ld      a, (ERRCODE)
        ld      (1F04h), a
        ld      hl, (GLINEX)
        ld      (1F05h), hl
        ld      hl, (GLINEY)
        ld      (1F07h), hl

        ld      hl, 1F10h       ; LCD bytes of pixels 0-9, row 0
        ld      b, 10
        ld      de, 0000h
        call    LDPSTR

        xor     a
        ld      (PRTFLAGS), a   ; and before CLS
        ld      ix, eol - 1
        call    CLS
        ld      a, 0
        rla
        ld      (1F09h), a
        ld      a, (PRTFLAGS)
        and     1
        ld      (1F0Ah), a
        ret

eol:    defb    0Dh
