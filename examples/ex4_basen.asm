; BASE-N program loader 04:FFD1 (BASENLOAD): put the built-in BASE-N BASIC program in the BASIC area
; Far call 04:FFD1h (-> 04:C743h); BASEN (BCA3h, 00:A218h) calls it, then
; runs "G.100". Sets 7901h = 02h (CAPS only), 7902h = 40h (RUN mode),
; 7903h AND 7Dh, 7904h = 0, redraws the symbols (BFE8h). If a BASIC
; program exists: screen cleared, CLRBAS asks "BASIC DELETE OK? (Y)" on
; row 3; other key -> Cy = 1, program kept. Then LOAD "BASE_N" (LOADST,
; 04:C575h): a RAM file BASE_N.BAS replaces the built-in program! Else the
; built-in program (0AEAh bytes at 04:C7B2h, line 100 "*INIT") is copied
; to (BASSTART)+1; Cy = 1 if there is not enough free memory. Finally
; 13:FFF4h with A = 0 and 79D9h bit 4 (password) cleared. Cy = 0 = done.
; Here: empty program -> built-in program, 0AEBh bytes incl. the start marker.
; @expect mem 1F00 00 EB 0A 02 40
; @expect mem 201C 00 64 06 2A 49 4E 49 54 0D
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_BASENLOAD
        ld      a, 0
        rla
        ld      (1F00h), a              ; Cy
        ld      hl, (BASEND)
        ld      de, (BASSTART)
        or      a
        sbc     hl, de
        ld      (1F01h), hl             ; program size
        ld      a, (7901h)
        ld      (1F03h), a              ; locks: CAPS
        ld      a, (MODEFLAGS)
        ld      (1F04h), a              ; 40h = RUN mode
        ret
