;! provides: rt_g_pset rt_g_line rt_g_box rt_g_boxf rt_g_point rt_g_circle rt_g_paint rt_g_gprint
;! needs: rt_throw
; The graphics words, through BASIC's graphics engine in ROM banks 0Dh and 0Eh (far calls
; through FARCALL, 0BB6Bh). The drawing mode (GMODE) and dash pattern (GPATTERN) are set by
; the words of lib/targets/g850/prelude.fs before they call these routines.
; Machine-word convention (src/ir/prims.h): arguments in BC, DE, HL (top of the stack last),
; result in HL; keep IX (the ROM's CIRCLE and PAINT change it).

GMODE   equ     777Fh                   ; 0 reset, 1 set, 2 XOR
LCDRDPIX equ    0BC40h                  ; HL = x, DE = y: C = LCD byte, A = mask; Cy = 1 off screen

; (PSET) ( x y -- ): one point, with the mode and pattern in RAM
rt_g_pset:
        ld      bc, rt_g_far_pset
rt_g_xy:                                ; DE = x, HL = y; call the far stub at BC
        ex      de, hl                  ; HL = x, DE = y
        push    ix
        call    rt_g_jp_bc
        pop     ix
        ret
rt_g_jp_bc:
        push    bc
        ret

; (LINE) (BOX) (BOXF) ( x1 y1 -- ): to the end point in GLINEX/GLINEY (7967h/7969h)
rt_g_line:
        ld      bc, rt_g_far_line
        jr      rt_g_xy
rt_g_box:
        ld      bc, rt_g_far_box
        jr      rt_g_xy
rt_g_boxf:
        ld      bc, rt_g_far_boxf
        jr      rt_g_xy

; POINT ( x y -- n ): 1 if the point is set, 0 if clear, -1 if off the screen
rt_g_point:
        ex      de, hl
        push    ix
        call    LCDRDPIX
        pop     ix
        ld      hl, -1
        ret     c
        and     c
        ld      hl, 0
        ret     z
        inc     l
        ret

; (CIRCLE) ( x y r -- ): a full circle with the mode in GMODE; throws -(1000+e) on ROM error e
; (60h: fewer than 1440 bytes free after the BASIC program)
rt_g_circle:
        ld      (rt_g_circle_blk), bc   ; x
        ld      (rt_g_circle_blk + 2), de ; y
        ld      (rt_g_circle_blk + 4), hl ; r
        ld      a, (GMODE)
        ld      (rt_g_circle_blk + 1Eh), a
        xor     a
        ld      (7C6Dh), a              ; no radius lines at the ends
        ld      (7C6Eh), a
        ld      hl, rt_g_circle_blk
        push    ix
        call    rt_g_far_circle
        pop     ix
        ret     nc
        jr      rt_g_error

; (PAINT) ( x y n -- ): flood fill from (x,y) with pattern n (1-6, else THROW -24);
; throws -(1000+e) on ROM error e
rt_g_paint:
        dec     hl                      ; n - 1 must be 0-5
        ld      a, h
        or      a
        jr      nz, rt_g_range
        ld      a, l
        cp      6
        jr      nc, rt_g_range
        inc     a                       ; A = n
        ld      h, b
        ld      l, c                    ; HL = x, DE = y
        push    ix
        call    rt_g_far_paint
        pop     ix
        ret     nc
rt_g_error:
        ld      e, a
        ld      d, 0
        ld      hl, -1000
        or      a
        sbc     hl, de
        jp      rt_throw
rt_g_range:
        ld      hl, -24                 ; invalid numeric argument
        jp      rt_throw

; (GPRINT) ( c-addr u -- ): u 8-dot columns (bit 0 at the top) at GCURX/GCURY, moving right
rt_g_gprint:
        push    ix
        ld      b, h
        ld      c, l
rt_g_gprint_1:
        ld      a, b
        or      c
        jr      z, rt_g_gprint_2
        ld      a, (de)
        push    bc
        push    de
        call    rt_g_far_gprcol
        pop     de
        pop     bc
        inc     de
        dec     bc
        jr      rt_g_gprint_1
rt_g_gprint_2:
        pop     ix
        ret

; far-call stubs (FARCALL, bank, address)
rt_g_far_pset:   call 0BB6Bh
                 defb 0Dh
                 defw 0FFD0h
rt_g_far_line:   call 0BB6Bh
                 defb 0Dh
                 defw 0FFD3h
rt_g_far_box:    call 0BB6Bh
                 defb 0Dh
                 defw 0FFD6h
rt_g_far_boxf:   call 0BB6Bh
                 defb 0Dh
                 defw 0FFD9h
rt_g_far_circle: call 0BB6Bh
                 defb 0Dh
                 defw 0FFC4h
rt_g_far_paint:  call 0BB6Bh
                 defb 0Dh
                 defw 0FFC7h
rt_g_far_gprcol: call 0BB6Bh
                 defb 0Eh
                 defw 0FFA3h

; CIRCLE's parameter block (the ROM copies it to 7C00h)
rt_g_circle_blk:
        defw    0, 0, 0                                         ; x, y, radius
        defb    00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h          ; start angle 0 (BCD)
        defb    00h, 20h, 36h, 00h, 00h, 00h, 00h, 00h          ; end angle 360
        defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h          ; ratio 1
        defb    1                                               ; mode, from GMODE
        defb    0                                               ; no fill
