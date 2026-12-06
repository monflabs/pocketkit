; PIC-tool status messages and the Y/N prompt of bank 15h (15:FFDF-FFEB).
; Each routine clears text row 5 and writes a fixed 24-character message there
; (through BFF1h). 15:FFDF "Assembling...", 15:FFE2 "Disassembling...",
; 15:FFE5 "Reading...  nnnnnwords" and 15:FFE8 "Loading...  nnnnnwords" (DE = the
; count, unsigned, right-aligned in columns 11-15, leading zeros as spaces).
; All four first call SYM0ON (BFCAh): the BUSY symbol (7901h bit 0) is switched on.
; 15:FFEB shows "  TEXT DELETE OK? (Y)" and waits for one key (GETCHRC BCCAh):
; Y or y -> Cy = 0, any other key -> Cy = 1. The rows are moved up with SCROLL
; (BFEBh) between the calls so that all messages stay visible. Last, 15:FFF4
; clears the PIC words 7732h and 7736h (7734h is kept; 15:FFF1 also sets 7734h
; = 0100h).
; @keys 07 16
; @expect text 1 "Assembling..."
; @expect text 2 "Disassembling..."
; @expect text 3 "Reading...  1234words"
; @expect text 4 "Loading...     7words"
; @expect text 5 "  TEXT DELETE OK? (Y)"
; @expect mem 1F00 01 00 01
; @expect mem 7732 00 00 AA AA 00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR                  ; clear the screen (CLS is the BASIC statement)
        call    SYM0OFF
        FAR     V_PASMMSG
        call    SCROLL
        FAR     V_PDISMSG
        call    SCROLL
        ld      de, 1234
        FAR     V_PREADMSG
        call    SCROLL
        ld      de, 7
        FAR     V_PLOADMSG
        ld      a, (7901h)
        and     01h
        ld      (1F00h), a      ; 1: BUSY symbol on
        call    SCROLL
        FAR     V_PDELASK       ; key Y
        ld      a, 0
        rla
        ld      (1F01h), a      ; Cy = 0
        FAR     V_PDELASK       ; key N
        ld      a, 0
        rla
        ld      (1F02h), a      ; Cy = 1
        ld      hl, 7732h
        ld      b, 6
fill:   ld      (hl), 0AAh
        inc     hl
        djnz    fill
        FAR     V_PICCLR
        ret
