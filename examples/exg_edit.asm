; The line-editor pieces of bank 0Dh (0D:FFDC-FFFD): insert, BS, DEL, INS, cursor left/right.
; EDKEY (BFDFh) dispatches each editing key to one of these vectors (the far
; calls are at 00:B63Bh-B7B8h). They work on the input line at INBUF (7C00h):
; 7924h = cursor index, 7925h = end index (the 0Dh), 7927h = first editable
; index, 7926h = limit; 779Ah bit 0 = insert mode. They redraw the line and
; the cursor themselves. Start a line with INPROMPT, then:
;   type "ABCD" with EDKEY, cursor left twice (cursor index 2),
;   INS on, insert 'X' (0D:FFDC: Cy = 1, "ABXCD"), insert the 2-byte string
;   "12" (0D:FFDF: "ABX12CD"), BS (deletes '2'), DEL (deletes 'C'),
;   INS off, 0D:FFDC with 'Z': Cy = 0 (overwrite mode: the caller stores it,
;   nothing changes here), cursor right (onto the end), TAB (0D:FFEE: to the
;   next multiple of 7905h = 7; past the end the line is padded with spaces).
; 1F00h = INBUF (8 bytes), 1F08h = Cy of both 0D:FFDC calls, 1F0Ah = 7924h-7925h,
; 1F0Ch = 779Ah at the end.
; @expect mem 1F00 4142583144 20200D
; @expect mem 1F08 0100 0707 00
; @expect text 0 "ABX1D  _"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR
        ld      a, 0FFh
        ld      (LASTROW), a    ; the line starts on row 0
        call    INPROMPT
        ld      hl, text
type:   ld      a, (hl)
        or      a
        jr      z, typed
        push    hl
        ld      (EDKEYCHR), a
        xor     a
        ld      (EDKEYCHR+1), a ; 7907h = 0: a plain character, not a keyword
        call    EDKEY
        pop     hl
        inc     hl
        jr      type

typed:  FAR     V_EDLEFT
        FAR     V_EDLEFT        ; cursor on 'C'
        FAR     V_EDINS         ; insert mode on
        ld      a, 'X'
        FAR     V_EDINSCH
        ld      a, 0
        rla
        ld      (1F08h), a      ; 1: inserted
        ld      hl, ins
        ld      bc, 2
        FAR     V_EDINSSTR      ; "12"
        FAR     V_EDBS
        FAR     V_EDDEL
        FAR     V_EDINS         ; insert mode off
        ld      a, 'Z'
        FAR     V_EDINSCH
        ld      a, 0
        rla
        ld      (1F09h), a      ; 0: not inserted, A = 'Z' for the caller
        FAR     V_EDRIGHT
        FAR     V_EDTAB         ; to index 7 (TAB width 7905h = 7): pads with spaces

        ld      hl, INBUF
        ld      de, 1F00h
        ld      bc, 8
        ldir
        ld      hl, (EDCURIX)
        ld      (1F0Ah), hl     ; cursor and end index
        ld      a, (EDINSMODE)
        ld      (1F0Ch), a
        ret

text:   defm    "ABCD"
        defb    0
ins:    defm    "12"
