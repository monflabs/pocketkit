; RANDOMIZE from machine code: 02:FF3D (RANDOMIZEST, 02:EA26).
; The RND seed is the 8-byte BCD number at 7A78h-7A7Fh (RND 02:C14A reads it as
; 0.xxxx and writes the next one back). RANDOMIZE takes no argument (IX is not
; read); it mixes the 2-byte BCD counter at 7A9Ch (advanced by GETKEY's tick event 7Ch, it
; survives power-off) with the old seed into a new seed. Destroys X, Y.
; Same seed + same counter -> same sequence; a different counter -> different.
; Here: seed S, counter 1234: RANDOMIZE, RND 0.5 twice (equal), then counter
; 1235 (different). 1F00 = 1 if equal, 1F01 = 1 if different.
; @expect mem 1F00 01 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, 3412h       ; BCD 1234 (low byte first)
        ld      de, 1F10h
        call    one
        ld      hl, 3412h
        ld      de, 1F18h
        call    one
        ld      hl, 3512h
        ld      de, 1F20h
        call    one
        ld      hl, 1F10h
        ld      de, 1F18h
        call    cmp8
        ld      (1F00h), a      ; 1: same
        ld      hl, 1F10h
        ld      de, 1F20h
        call    cmp8
        xor     1
        ld      (1F01h), a      ; 1: different
        ret

; one: counter = HL, fixed seed, RANDOMIZE, X = RND 0.5 -> 8 bytes at DE
one:    push    de
        ld      (TICKCNT), hl
        ld      hl, seed
        ld      de, RNDSEED
        ld      bc, 8
        ldir
        FAR     V_RANDOMST
        ld      hl, half
        ld      de, REG_X
        ld      bc, 8
        ldir
        FAR     V_RND
        pop     de
        ld      hl, REG_X
        ld      bc, 8
        ldir
        ret

; cmp8: A = 1 if the 8 bytes at HL and DE are equal, else 0
cmp8:   ld      b, 8
cl:     ld      a, (de)
        cp      (hl)
        ld      a, 0
        ret     nz
        inc     hl
        inc     de
        djnz    cl
        inc     a
        ret

seed:   defb    99h, 90h, 12h, 34h, 56h, 78h, 90h, 12h
half:   defb    99h, 90h, 50h, 00h, 00h, 00h, 00h, 00h
