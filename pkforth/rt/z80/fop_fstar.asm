;! provides: rt_fstar
;! needs: rt_fop2 rt_m_fmul
; F* in --size mode (see fop2.asm).
rt_fstar:
        ld      b, h
        ld      c, l
        ld      hl, rt_m_fmul
        jp      rt_fop2
