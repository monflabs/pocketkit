;! provides: rt_fplus
;! needs: rt_fop2 rt_m_fadd
; F+ in --size mode (see fop2.asm).
rt_fplus:
        ld      b, h
        ld      c, l
        ld      hl, rt_m_fadd
        jp      rt_fop2
