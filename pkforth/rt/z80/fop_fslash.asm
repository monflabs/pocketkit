;! provides: rt_fslash
;! needs: rt_fop2 rt_m_fdivy
; F/ in --size mode (see fop2.asm).
rt_fslash:
        ld      b, h
        ld      c, l
        ld      hl, rt_m_fdivy
        jp      rt_fop2
