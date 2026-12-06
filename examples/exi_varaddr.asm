; Find or create a BASIC variable by name without parsing text: VARADDR (BE9Bh).
; Put the name in 7F0Ah/7F0Bh and the type flags in 7F33h (as VARNAME BF19h
; would leave them), set 7F33h bit 1 to create a missing variable, and call
; VARADDR: IY = HL = address of the value - 1 (fixed or dynamic variable).
;   7F33h bit 4 = fixed variable A-Z (7F0Bh = 0), bit 2 = string, bit 1 = create
;   Dynamic: 7F0Bh = 2nd character (+40h for a string name). A = element size.
;   Missing and bit 1 clear: Z = 1, A = 0, Cy = 0; IY is not changed.
; Here: XY = 12.5 is created and written by machine code, then BASIC's
; evaluator reads it back (EVALSTR "XY*2" = 25); fixed variable C is located
; at 78B8h (IY = 78B7h); QQ (not created) gives Z = 1.
; @expect mem 1F00 B778 01
; @expect mem 1F04 0010250000000000
; @expect text 0 "XY*2=25"
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        CLRSCR
        call    CLRVARS         ; CLEAR: no dynamic variables

        ld      hl, 'X' + 'Y' * 256
        ld      (VNAME), hl
        ld      a, 02h          ; numeric, two letters, create if missing
        ld      (VFLAGS), a
        call    VARADDR         ; IY = value - 1 of the new XY
        ret     c
        push    iy
        pop     de
        inc     de
        ld      hl, v125
        ld      bc, 8
        ldir                    ; XY = 12.5

        ld      hl, 'C'         ; fixed variable C: 2nd byte 0
        ld      (VNAME), hl
        ld      a, 10h
        ld      (VFLAGS), a
        call    VARADDR
        ld      (1F00h), iy     ; 78B7h: C is at 78B8h

        ld      hl, 'Q' + 'Q' * 256
        ld      (VNAME), hl
        xor     a               ; find only
        ld      (VFLAGS), a
        call    VARADDR         ; Z = 1, A = 0: no such variable (IY unchanged)
        ld      a, 0
        jr      nz, found
        inc     a
found:  ld      (1F02h), a      ; 01h = missing

        EVALSTR "XY*2"
        ret     c
        STX     1F04h           ; 25
        PRINTAT 0, 0, "XY*2="
        PRINTNUM 0, 5
        ret

v125:   defb    00h, 10h, 12h, 50h, 00h, 00h, 00h, 00h  ; 12.5
