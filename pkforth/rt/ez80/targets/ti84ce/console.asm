;! provides: rt_emit
;! needs:
; EMIT for the TI-84 Plus CE (--target ti84ce), through TI-OS (addresses from CE-Programming's
; ti84pce.inc): 0Ah (CR) is ti.NewLine, 0Ch (PAGE) ti.ClrScrnFull and ti.HomeUp, any other
; byte goes to ti.PutC as it is, in TI's large font. In: A = character. Keeps every register.
rt_emit:
        push    af
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ld      iy, 0D00080h            ; ti.flags: TI-OS wants it in IY
        cp      0Ah
        jr      z, rt_emit_cr
        cp      0Ch
        jr      z, rt_emit_page
        call    0207B8h                 ; ti.PutC
        jr      rt_emit_end
rt_emit_cr:
        call    0207F0h                 ; ti.NewLine
        jr      rt_emit_end
rt_emit_page:
        call    020810h                 ; ti.ClrScrnFull
        call    020828h                 ; ti.HomeUp
rt_emit_end:
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret
