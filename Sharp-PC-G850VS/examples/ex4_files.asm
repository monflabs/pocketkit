; FILES statement handler 04:FFEB (FILESST): file browser; "B" starts at the last file
; Far call 04:FFEBh (-> 04:C033h), the handler of FILES (token 1Ch).
; IX = argument text - 1: empty (0Dh) or the letter B (then 0Dh). B sets 7911h
; bit 0 so that DIRFIRST starts at the LAST file; no B clears it. Then the
; FILESMENU browser (BDF9h) runs: up/down move, BREAK/CLS leave, SHIFT+M
; (LOAD) loads the selected BAS file. Afterwards the screen is cleared when
; the statement ends (0Dh or ':' follows), 7923h = FFh.
; Out: A and Cy from FILESMENU (A = 0, Cy = 0 when loaded or left).
; Anything else after FILES: Cy = 1, ERRCODE = 10h (syntax).
; Here: save P1 (3 lines) and P2 (1 line), empty the program, FILES B +
; SHIFT+M loads P2 (the last file) without moving; then FILES X -> error 10h.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 97
; @expect text 0 ""
; @expect mem 1F00 00 00 08 01 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, p1-1
        call    FILESAVE                ; P1: the 3-line program
        ld      hl, (BASSTART)
        ld      bc, 8
        add     hl, bc
        ld      (hl), 0FFh              ; keep only line 10
        ld      (BASEND), hl
        ld      ix, p2-1
        call    FILESAVE                ; P2: 1 line
        ld      hl, (BASSTART)
        inc     hl
        ld      (hl), 0FFh              ; empty program
        ld      (BASEND), hl

        ld      hl, 0
        ld      (SELHDR), hl
        ld      ix, argb-1
        FAR     V_FILESST               ; FILES B, key SHIFT+M
        ld      (1F00h), a
        ld      a, 0
        rla
        ld      (1F01h), a
        ld      hl, (BASEND)
        ld      de, (BASSTART)
        or      a
        sbc     hl, de
        ld      a, l
        ld      (1F02h), a              ; 8 = P2 loaded

        ld      ix, argx-1
        FAR     V_FILESST               ; FILES X: syntax error
        ld      a, 0
        rla
        ld      (1F03h), a
        ld      a, (ERRCODE)
        ld      (1F04h), a
        ret
p1:     defm    "\"P1\"", 0Dh
p2:     defm    "\"P2\"", 0Dh
argb:   defm    "B", 0Dh
argx:   defm    "X", 0Dh
