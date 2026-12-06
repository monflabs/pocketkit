; Romaji-to-kana conversion 04:FFD6 (ROMAKANA): "KA" -> B6h, "KYA" -> B7h ACh, ...
; Far call 04:FFD6h (-> 04:DC8Bh). This is the kana-lock romaji input of the
; line editor (00:B53Eh, letters collected at 7906h-7908h).
; In:  HL = buffer: 1-3 ASCII letters, then 00h; at least 4 bytes long
;      (the result is copied back with a 4-byte LDIR).
; Out: Cy = 1, A = 0: complete syllable, buffer = kana code(s) + 00h.
;      Cy = 1, A = 1: buffer[0] = small TSU (AFh, doubled consonant "KK") or
;        N (DDh, "NN"/"N"+consonant); buffer[1] = the letter that starts the
;        next syllable (left in place for the caller).
;      Cy = 0, A = 0: valid prefix ("K", "KY", "SH"): wait for more letters.
;      Cy = 0, A <> 0: not romaji ("X" ...).
; Lower-case vowels give the small kana (a -> A7h); consonants ignore case.
; HL kept; BC DE destroyed; 7F18h-7F1Bh (REG_Y) used as scratch.
; Results at 1F00h, 4 bytes per case: Cy, A, buffer[0], buffer[1].
; @expect mem 1F00 01 00 B6 00  01 00 B7 AC  01 00 A7 00  01 00 BC AC
; @expect mem 1F10 01 01 DD 4E  01 01 AF 4B  00 00 4B 00  00 01 58 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, cases
        ld      de, 1F00h
loop:   ld      a, (hl)
        or      a
        ret     z                       ; end of the case list
        push    de
        ld      de, buf                 ; copy one case (4 bytes) to buf
        ld      bc, 4
        ldir
        push    hl
        ld      hl, buf
        FAR     V_ROMAKANA
        pop     hl
        pop     de
        push    af                      ; store Cy, A, buf[0], buf[1]
        ld      a, 0
        rla
        ld      (de), a
        inc     de
        pop     af
        ld      (de), a
        inc     de
        ld      a, (buf)
        ld      (de), a
        inc     de
        ld      a, (buf+1)
        ld      (de), a
        inc     de
        jr      loop

cases:  defm    "KA", 0, 0
        defm    "KYA", 0
        defm    "a", 0, 0, 0
        defm    "SHA", 0
        defm    "NN", 0, 0
        defm    "KK", 0, 0
        defm    "K", 0, 0, 0
        defm    "X", 0, 0, 0
        defb    0
buf:    defs    4
