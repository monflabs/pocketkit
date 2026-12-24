;! provides: rt_emit rt_ti_init rt_ti_done
;! needs:
; The console of a TI-92 Plus program: text in the 6x8 font, drawn by AMS's ROM calls, on the
; screen but its status line (ScrRect), scrolled up a line at its bottom. The ROM calls
; (numbers from GCC4TI's graph.h; the address of their jump table is at 0000C8h) take their
; arguments on the stack, shorts as words, and change D0-D2/A0-A1.
;   DrawChar 1A4h (x, y, c, Attr)            ClrScr 19Eh ()
;   FontSetSys 18Fh (Font) -> previous       ScrRectScroll 18Bh (rect, clip, NumRows, Attr)
;   ScrRect 2Fh: the address of the screen's rectangle x0, y0, x1, y1 (bytes)
; EMIT: D0 = character, 0Ah for CR, 0Ch for PAGE. Keeps every register.

rt_ti_x:    dc.w    0                   ; the cursor, in dots
rt_ti_y:    dc.w    0
rt_ti_font: dc.w    0                   ; AMS's font, restored at the end

rt_emit:
        movem.l d0-d2/a0-a1,-(sp)
        and.w   #$FF,d0
        cmp.w   #10,d0
        beq.s   rt_emit_cr
        cmp.w   #12,d0
        beq     rt_emit_page
        move.l  $C8.w,a0
        move.l  $2F*4(a0),a0            ; ScrRect
        moveq   #0,d1
        move.b  2(a0),d1                ; x1
        sub.w   #5,d1                   ; the last x a character fits at
        cmp.w   rt_ti_x,d1
        bge.s   rt_emit_draw
        bsr.s   rt_emit_nl              ; the line is full: the next one (only now, so that
                                        ; a CR after a full line makes no empty line)
rt_emit_draw:
        move.w  #4,-(sp)                ; A_REPLACE
        move.w  d0,-(sp)
        move.w  rt_ti_y,-(sp)
        move.w  rt_ti_x,-(sp)
        move.l  $C8.w,a0
        move.l  $1A4*4(a0),a0           ; DrawChar
        jsr     (a0)
        addq.l  #8,sp
        addq.w  #6,rt_ti_x
        bra.s   rt_emit_ret
rt_emit_cr:
        bsr.s   rt_emit_nl
        bra.s   rt_emit_ret
; the next line, scrolling at the bottom. Keeps D0.
rt_emit_nl:
        move.w  d0,-(sp)
        clr.w   rt_ti_x
        addq.w  #8,rt_ti_y
        move.l  $C8.w,a0
        move.l  $2F*4(a0),a1            ; ScrRect
        moveq   #0,d0
        move.b  3(a1),d0                ; y1
        sub.w   #7,d0                   ; the last y a line fits at
        cmp.w   rt_ti_y,d0
        bge.s   rt_emit_nl_ret
        subq.w  #8,rt_ti_y              ; at the bottom: scroll up a line
        clr.w   -(sp)                   ; A_REVERSE: clear the new line
        move.w  #8,-(sp)
        move.l  a1,-(sp)
        move.l  a1,-(sp)
        move.l  $18B*4(a0),a0           ; ScrRectScroll
        jsr     (a0)
        lea     12(sp),sp
rt_emit_nl_ret:
        move.w  (sp)+,d0
        rts
rt_emit_ret:
        movem.l (sp)+,d0-d2/a0-a1
        rts
rt_emit_page:
        move.l  $C8.w,a0
        move.l  $19E*4(a0),a0           ; ClrScr
        jsr     (a0)
        clr.w   rt_ti_x
        clr.w   rt_ti_y
        bra.s   rt_emit_ret

; at the start: the 6x8 font, a clear screen, the cursor at the top
rt_ti_init:
        move.w  #1,-(sp)                ; F_6x8
        move.l  $C8.w,a0
        move.l  $18F*4(a0),a0           ; FontSetSys
        jsr     (a0)
        addq.l  #2,sp
        and.w   #$FF,d0
        move.w  d0,rt_ti_font
        moveq   #12,d0
        bra     rt_emit

; at the end: AMS's font back
rt_ti_done:
        move.w  rt_ti_font,-(sp)
        move.l  $C8.w,a0
        move.l  $18F*4(a0),a0           ; FontSetSys
        jsr     (a0)
        addq.l  #2,sp
        rts
