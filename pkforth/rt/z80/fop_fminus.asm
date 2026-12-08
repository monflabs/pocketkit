;! provides: rt_fminus
;! needs: rt_fop2 rt_m_fsuby
; F- in --size mode (see fop2.asm).
rt_fminus:
        ld      b, h
        ld      c, l
        ld      hl, rt_m_fsuby
        jp      rt_fop2
