; Show a result like the RUN-mode calculator: SHOWANS (BE68h), SAVEANS
; (BE47h), CONSTCALC (BCD9h).
; SHOWANS: numeric X -> 24 characters right-aligned (BASIC's own result
; format) at 7A60h, copied to 7F10h-7F27h (X, Y, Z are overwritten), and
; printed on the row below the cursor row (7923h) when 79DAh bit 0 is set
; (it is at the RUN-mode prompt); row 5 scrolls. LPRINT too if 7904h bit 6.
; SAVEANS: Y = X; for a number also 79A0h = X; then 79C8h = X: the ANS key
; recalls 79C8h.
; CONSTCALC: with CONST on (7903h bit 3) and X a number: X = X op constant
; (constant at 7990h, operator character at 796Dh), then SAVEANS. With CONST
; off it is just SAVEANS.
; @expect text 1 "                   4115."
; @expect mem 79C8 0010150000000000
; @expect mem 79A0 0010150000000000
; @expect mem 1F00 0010125000000000
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        CLRSCR
        xor     a
        ld      (LASTROW), a     ; output goes to row 1
        ld      hl, DISPFLG
        ld      a, (hl)
        push    af
        set     0, (hl)
        LDX     v4115
        call    SHOWANS        ; row 1: "                   4115."
        pop     af
        ld      (DISPFLG), a

        LDX     v125
        call    SAVEANS         ; ANS = 12.5
        ld      hl, 79C8h
        ld      de, 1F00h
        ld      bc, 8
        ldir

        ld      hl, v3          ; CONST *3
        ld      de, CONSTVAL
        ld      bc, 8
        ldir
        ld      a, '*'
        ld      (CALCOP), a
        ld      hl, SYSFLAGS
        ld      a, (hl)
        push    af
        set     3, (hl)         ; CONST on
        LDX     v5
        call    CONSTCALC         ; X = 5 * 3 = 15, ANS = 15
        pop     af
        ld      (SYSFLAGS), a
        ret

v4115:  defb    00h, 30h, 41h, 15h, 00h, 00h, 00h, 00h
v125:   defb    00h, 10h, 12h, 50h, 00h, 00h, 00h, 00h
v3:     defb    00h, 00h, 30h, 00h, 00h, 00h, 00h, 00h
v5:     defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h
