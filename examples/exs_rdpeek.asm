; RDPEEK (BFA9h) and RDSKIP (BFA3h): look at / drop the next byte of the legacy serial input buffer.
; The legacy 11-pin receiver (chapter 6.6) collects a line in the buffer at 7B00h, ending
; with 00h; (78E7h) points at the next byte; 78ECh bit 7 = no more data on the line.
; RDPEEK: A = next byte, not consumed; the EOF character (78EFh) is returned as 1Ah; Cy = 0.
;         Buffer empty and 78ECh bit 7 set: Cy = 1, A = FFh. Buffer empty otherwise: it
;         receives the next line first (RDBSR1: waits for the line, BREAK ends it).
; RDSKIP: reads and drops one byte (same refill rules); AF is preserved.
; ROM bug: RDPEEK at the end of the data (Cy = 1) still moves (78E7h) back by one, so
; the last byte would be read again. Test Cy and stop.
; Here the buffer holds "AB", 0 with 78ECh bit 7 set (no device needed).
; @expect mem 1F00 41 00 42 02 FF 01 01
        include "g850.inc"
        org     0100h

        ld      hl, txt                 ; fake a received line
        ld      de, 7B00h
        ld      bc, 3
        ldir
        ld      hl, 7B00h
        ld      (78E7h), hl
        ld      a, 80h
        ld      (78ECh), a              ; end of the data
        call    RDPEEK
        ld      (1F00h), a              ; 'A'
        call    RDPEEK
        call    cy
        ld      (1F01h), a              ; still there, Cy = 0
        call    RDSKIP                  ; drop 'A'
        call    RDPEEK
        ld      (1F02h), a              ; 'B'
        call    RDSKIP
        ld      a, (78E7h)
        ld      (1F03h), a              ; pointer at 7B02h (the 00h)
        call    RDPEEK                  ; end
        ld      (1F04h), a              ; FFh
        call    cy
        ld      (1F05h), a              ; Cy = 1
        ld      a, (78E7h)
        ld      (1F06h), a              ; 01h: moved back (bug)
        ret
cy:     ld      a, 0
        rla
        ret
txt:    defb    'A', 'B', 0
