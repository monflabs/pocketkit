;! provides: rt_and rt_or rt_xor
;! needs:
; AND OR XOR: HL = HL op DE. The eZ80 has no instruction for the top byte of HL alone: it is
; reached in memory, under the data stack. Uses A.
rt_and:
        ld      (ix-3), hl
        ld      (ix-6), de
        ld      a, l
        and     e
        ld      l, a
        ld      a, h
        and     d
        ld      h, a
        ld      a, (ix-1)
        and     (ix-4)
        ld      (ix-3), hl
        ld      (ix-1), a
        ld      hl, (ix-3)
        ret
rt_or:
        ld      (ix-3), hl
        ld      (ix-6), de
        ld      a, l
        or      e
        ld      l, a
        ld      a, h
        or      d
        ld      h, a
        ld      a, (ix-1)
        or      (ix-4)
        ld      (ix-3), hl
        ld      (ix-1), a
        ld      hl, (ix-3)
        ret
rt_xor:
        ld      (ix-3), hl
        ld      (ix-6), de
        ld      a, l
        xor     e
        ld      l, a
        ld      a, h
        xor     d
        ld      h, a
        ld      a, (ix-1)
        xor     (ix-4)
        ld      (ix-3), hl
        ld      (ix-1), a
        ld      hl, (ix-3)
        ret
