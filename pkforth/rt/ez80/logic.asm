;! provides: rt_and rt_or rt_xor
;! needs:
; AND OR XOR ( x1 x2 -- x3 ), byte by byte in memory: the eZ80 has no instruction for the
; top byte of HL alone. x2 goes to the free cell below the stack (IX-3).
rt_and:
        ld      (ix-3), hl
        ld      a, (ix-3)
        and     (ix+0)
        ld      (ix+0), a
        ld      a, (ix-2)
        and     (ix+1)
        ld      (ix+1), a
        ld      a, (ix-1)
        and     (ix+2)
        jr      rt_logic_out
rt_or:
        ld      (ix-3), hl
        ld      a, (ix-3)
        or      (ix+0)
        ld      (ix+0), a
        ld      a, (ix-2)
        or      (ix+1)
        ld      (ix+1), a
        ld      a, (ix-1)
        or      (ix+2)
        jr      rt_logic_out
rt_xor:
        ld      (ix-3), hl
        ld      a, (ix-3)
        xor     (ix+0)
        ld      (ix+0), a
        ld      a, (ix-2)
        xor     (ix+1)
        ld      (ix+1), a
        ld      a, (ix-1)
        xor     (ix+2)
rt_logic_out:
        ld      (ix+2), a
        ld      hl, (ix+0)
        lea     ix, ix+3
        ret
