;! provides: rt_emit rt_xy rt_getxy
;! needs:
; EMIT: terminal-style character output with an x/y cursor, lazy wrap at column 24,
; scrolling, and control codes 8-13 and 28-31.
; Ported from Forth850 v1.4 (EMIT, get_xy, emit_control).
; Copyright (c) 2022, Robert van Engelen. BSD 3-Clause License (see pkforth/README.md).

; PC-G850V(S) ROM routines (the same values as Sharp-PC-G850VS/inc/g850.inc, which the kit checks)
PUTCHR  equ     0BE62h                  ; A = character, D = row, E = column; keeps DE
RPTCHR  equ     0BFEEh                  ; A = character, B = count, from D,E
SCROLL  equ     0BFEBh                  ; scroll up one text row; keeps DE
INSLN   equ     0BE65h                  ; insert a blank row at D

rt_xy:  defw    0                       ; x (column 0-24) then y (row 0-5)

; In: A = character. Keeps BC, DE, HL, IX.
rt_emit:
        push    hl
        push    de
        push    bc
        cp      20h
        jr      nc, rt_emit_print
        call    rt_emit_control
        jr      rt_emit_store
rt_emit_print:
        ld      c, a
        call    rt_getxy                ; DE = cursor, wrapped when beyond the right edge
        ld      a, c
        call    PUTCHR                  ; keeps DE
        inc     e
rt_emit_store:
        ld      (rt_xy), de
        pop     bc
        pop     de
        pop     hl
        ret

; DE = cursor; when x >= 24, wrap to the start of the next line (scrolling if needed).
rt_getxy:
        ld      de, (rt_xy)
        ld      a, e
        cp      24
        call    nc, rt_emit_crlf
        ld      (rt_xy), de
        ret

rt_emit_control:
        ld      de, (rt_xy)
        cp      08h                     ; BS: cursor left, wrapping to the line above
        jr      nz, rt_emit_tab
rt_emit_left:
        dec     e
        ret     p
        ld      e, 23
rt_emit_up:
        dec     d
        ret     p
        inc     d                       ; at the top: insert a line instead
        push    de
        ld      e, d
        call    INSLN
        pop     de
        ret
rt_emit_tab:
        cp      09h                     ; TAB: next multiple of 8
        jr      nz, rt_emit_lf
        ld      a, e
        and     0F8h
        add     a, 8
        cp      24
        ld      e, a
        ret     c
rt_emit_crlf:
        ld      e, 0
rt_emit_down:
        ld      a, d
        cp      5
        jr      nc, rt_emit_scroll
        inc     d
        ret
rt_emit_lf:
        cp      0Ah                     ; LF: new line
        jr      z, rt_emit_crlf
        cp      0Bh                     ; VT: scroll up
        jr      nz, rt_emit_ff
rt_emit_scroll:
        jp      SCROLL                  ; keeps DE
rt_emit_ff:
        cp      0Ch                     ; FF: clear the screen, cursor home
        jr      nz, rt_emit_cr
        ld      a, ' '
        ld      b, 144
        ld      de, 0
        push    de
        call    RPTCHR
        pop     de
        ret
rt_emit_cr:
        cp      0Dh                     ; CR: column 0
        jr      nz, rt_emit_right
        ld      e, 0
        ret
rt_emit_right:
        cp      1Ch                     ; cursor right
        jr      nz, rt_emit_cleft
        call    rt_getxy
        inc     e
        ret
rt_emit_cleft:
        cp      1Dh                     ; cursor left
        jr      z, rt_emit_left
        cp      1Eh                     ; cursor up
        jr      z, rt_emit_up
        cp      1Fh                     ; cursor down
        jr      z, rt_emit_down
        ret
