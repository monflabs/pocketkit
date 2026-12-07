;! provides: rt_max rt_min
;! needs:
; MAX / MIN: HL = the larger / smaller of HL and DE (signed). Keep IX, BC.
rt_max:
        ld      a, h
        xor     d
        jp      m, rt_max_1             ; signs differ
        sbc     hl, de                  ; CF = 0 after xor
        add     hl, de
        ret     nc                      ; HL >= DE
        ex      de, hl
        ret
rt_max_1:
        bit     7, h
        ret     z                       ; HL >= 0 > DE
        ex      de, hl
        ret
rt_min:
        ld      a, h
        xor     d
        jp      m, rt_min_1
        sbc     hl, de
        add     hl, de
        ret     c                       ; HL < DE
        ex      de, hl
        ret
rt_min_1:
        bit     7, h
        ret     nz                      ; HL < 0 <= DE
        ex      de, hl
        ret
