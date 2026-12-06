; Run-state helpers: USINGSAVE (BF8Bh), USINGREST (BDF3h), USINGEND (BE86h),
; PWCHECK (BE8Ch), and LISTCMD (BB9Eh) showing a page of the program.
; USINGSAVE: copy the USING format 79F8h-79FBh to 79D2h-79D5h, then USINGCLR.
; USINGREST: copy it back (79D2h-79D5h -> 79F8h-79FBh).
; USINGEND: if 7964h bit 0 (a USING set by a direct command) is set, clear
;   it and the USING format and return NZ (A = 1); otherwise Z, A kept.
; PWCHECK: NZ only when 7F36h bit 1 (direct mode) and 79D9h bit 4 (password
;   set) are both set: used to refuse POKE etc. with error 93h.
; LISTCMD: IX = text - 1 of the LIST arguments ("20" or nothing), 7F36h bit 1
;   set (direct mode): fills the screen with the program from that line, in
;   the PRO-mode editor's layout ("20:PRINT A"). Returns IX = 7DFEh.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 1F00 00000000 20070300 01 01 00 01
; @expect text 0 "20:PRINT A"
; @expect text 1 "30:GOTO 10"
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        ld      hl, 0720h
        ld      (USING_FLG), hl
        ld      a, 03h
        ld      (USING_DEC), a  ; USING "####,###.##"
        call    USINGSAVE        ; saved in 79D2h, USING off
        ld      hl, USING_FLG
        ld      de, 1F00h
        ld      bc, 4
        ldir                    ; 00 00 00 00
        call    USINGREST
        ld      hl, USING_FLG
        ld      de, 1F04h
        ld      bc, 4
        ldir                    ; 20 07 03 00 again

        ld      hl, 7964h
        set     0, (hl)
        call    USINGEND         ; NZ, A = 1, USING cleared
        ld      (1F08h), a
        xor     a
        inc     a               ; A = 1, Z = 0
        call    USINGEND         ; second time: Z = 1 (A unchanged)
        ld      a, 0
        jr      nz, t0
        inc     a
t0:     ld      (1F09h), a      ; 1 = Z

        ld      hl, RUNFLAGS
        set     1, (hl)         ; direct mode, no password
        call    PWCHECK
        ld      a, 0
        jr      z, t1
        inc     a
t1:     ld      (1F0Ah), a      ; 0: allowed
        ld      hl, PWFLAGS
        set     4, (hl)         ; pretend a password is set
        call    PWCHECK
        ld      a, 0
        jr      z, t2
        inc     a
t2:     ld      (1F0Bh), a      ; 1: refused
        ld      hl, PWFLAGS
        res     4, (hl)

        CLRSCR
        ld      ix, arg - 1
        call    LISTCMD         ; LIST 20 (7F36h bit 1 still set)
        ret

arg:    defm    "20"
        defb    0Dh
