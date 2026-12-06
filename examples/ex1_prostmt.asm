; RENUM, DELETE and LIST statement handlers: 01:FFB2, 01:FFB5, 01:FFA9.
; IX = argument text - 1, ended by 0Dh. All three work only in PRO mode
; (MODEFLAGS 7902h bit 5), else Cy = 1, ERRCODE = 12h. With a password
; (79D9h bit 4) or an empty program, RENUM and DELETE skip their arguments
; and return Cy = 0 doing nothing; LIST does the same with a password.
; Then: RENUM = RENUM BB98h (01:E053h), DELETE n / n- / -m / n-m deletes
; lines (DELLINES code), LIST = LISTCMD BB9Eh (01:C8D8h), which redraws the
; screen in the editor's layout. Line numbers are looked up with FINDLINE:
; set RUNFLAGS (7F36h) bit 1 (direct mode) first, or DELETE 105 fails (Cy = 1).
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10.
; RENUM 100,,5 -> 100/105/110 GOTO 100; DELETE 105; LIST.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 1F00 12 12 12 00 00
; @expect mem 201C 00 64 04 41 3D 35 0D 00 6E 06 FE 2B 1F 00 64 0D FF
; @expect text 0 "100:A=5"
; @expect text 1 "110:GOTO 100"
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, empty-1             ; RUN mode: three times error 12h
        FAR     V_RENUMST
        ld      a, (ERRCODE)
        ld      (1F00h), a
        ld      ix, empty-1
        FAR     V_DELETEST
        ld      a, (ERRCODE)
        ld      (1F01h), a
        ld      ix, empty-1
        FAR     V_LISTST
        ld      a, (ERRCODE)
        ld      (1F02h), a

        ld      hl, MODEFLAGS
        ld      a, (hl)
        push    af
        ld      (hl), 20h               ; PRO mode
        ld      hl, RUNFLAGS
        set     1, (hl)                 ; direct mode: line search from the start
        ld      ix, renum-1
        FAR     V_RENUMST
        sbc     a, a
        ld      (1F03h), a
        ld      ix, delete-1
        FAR     V_DELETEST
        sbc     a, a
        ld      (1F04h), a
        ld      ix, empty-1
        FAR     V_LISTST
        pop     de
        ld      a, d
        ld      (MODEFLAGS), a          ; back to RUN mode (flags kept)
        ld      hl, RUNFLAGS
        res     1, (hl)
        ret

empty:  defb    0Dh
renum:  defm    "100,,5"
        defb    0Dh
delete: defm    "105"
        defb    0Dh
