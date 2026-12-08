;! provides: rt_fslash
;! needs: rt_fop2 rt_m_fdivy rt_fdivzero
; F/ in --size mode (see fop2.asm).
rt_fslash:
        ld      a, h
        or      l
        jp      z, rt_fdivzero          ; as Forth850: the high cell of r2 is 0
        ld      b, h
        ld      c, l
        ld      hl, rt_m_fdivy
        jp      rt_fop2
