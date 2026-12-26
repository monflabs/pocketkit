;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround rt_fs2_in
;! needs: rt_m_fadd rt_m_fsuby rt_m_fmul rt_m_fdivy rt_m_ftrunc rt_m_ffloor rt_m_fround
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). HL = a, the cell that
; points at the top float; a float there is two cells as 2! stores them, the high one first.
; The routines of the float runtime (fmath_*.asm) take BCDE = the top float (BC its high
; cell), BCDE' = the one under it, and return BCDE, which replaces them. The caller pops the
; new TOS. Changes AF, BC, DE, HL and the alternate registers; keeps IX and IY.
rt_fsplus:
        call    rt_fs2_in
        call    rt_m_fadd
        jp      rt_fs2_out
rt_fsminus:
        call    rt_fs2_in
        call    rt_m_fsuby              ; y - x: r1 - r2
        jp      rt_fs2_out
rt_fsstar:
        call    rt_fs2_in
        call    rt_m_fmul
        jp      rt_fs2_out
rt_fsslash:
        call    rt_fs2_in
        call    rt_m_fdivy              ; y / x: r1 / r2
        jp      rt_fs2_out
rt_fstrunc:
        call    rt_fs1_in
        call    rt_m_ftrunc
        jp      rt_fs1_out
rt_fsfloor:
        call    rt_fs1_in
        call    rt_m_ffloor
        jp      rt_fs1_out
rt_fsround:
        call    rt_fs1_in
        call    rt_m_fround
        jp      rt_fs1_out

; HL = a -> BCDE = r2 (the top float), BCDE' = r1 (under it); rt_fsa = a + 1, rt_fsq = r1's
; place, where the result goes
rt_fs2_in:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ld      (rt_fsa), hl
        ex      de, hl
        call    rt_fs_ld
        inc     hl
        ld      (rt_fsq), hl
        exx
        ld      hl, (rt_fsq)
        call    rt_fs_ld
        exx
        ret
; BCDE -> r1's place, which becomes the top
rt_fs2_out:
        ld      hl, (rt_fsq)
        push    hl
        call    rt_fs_st
        pop     de
        ld      hl, (rt_fsa)
        ld      (hl), d
        dec     hl
        ld      (hl), e
        ret
; HL = a -> BCDE = the top float; rt_fsq = its place
rt_fs1_in:
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ex      de, hl
        ld      (rt_fsq), hl
        jr      rt_fs_ld
; BCDE -> the top float's place
rt_fs1_out:
        ld      hl, (rt_fsq)
; BCDE stored at HL; HL at its last byte
rt_fs_st:
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ret
; BCDE = the float at HL; HL at its last byte
rt_fs_ld:
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        ret

rt_fsa: defw    0                       ; a + 1
rt_fsq: defw    0                       ; where the result goes
