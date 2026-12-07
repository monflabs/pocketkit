;! provides: rt_catch rt_throw rt_handler
;! needs: rt_exec_de rt_rp rt_uncaught
; CATCH and THROW. A CATCH frame lives on the return stack (rt_rp), 6 bytes:
;   +0 previous handler, +2 saved SP (whole data stack in memory), +4 return address.
; rt_handler points to the newest frame, 0 when there is none.
; THROW restores SP and takes the TOS from memory, so the cells the xt changed keep their
; new values (4 5 ' T10 CATCH with T10 = 77 SWAP ABORT" leaves 4 77, as Hayes' tests
; expect). The call to the xt puts its return address on the TOS cell; every word that
; can throw pops it first (class keep is only given to words that cannot throw).

rt_handler: defw 0

; CATCH: DE = xt, HL = TOS, (SP) = return address of the caller.
rt_catch:
        pop     bc                      ; BC = return address
        push    hl                      ; the whole data stack is now in memory
        ld      ix, 0
        add     ix, sp                  ; IX = SP to restore on THROW
        ld      hl, (rt_rp)
        dec     hl
        ld      (hl), b
        dec     hl
        ld      (hl), c                 ; +4 return address
        push    ix
        pop     bc
        dec     hl
        ld      (hl), b
        dec     hl
        ld      (hl), c                 ; +2 saved SP
        ld      bc, (rt_handler)
        dec     hl
        ld      (hl), b
        dec     hl
        ld      (hl), c                 ; +0 previous handler
        ld      (rt_rp), hl
        ld      (rt_handler), hl
        pop     hl                      ; TOS back
        call    rt_exec_de              ; run xt
        push    hl                      ; returned normally: result 0 on top
        ld      hl, (rt_handler)
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      (rt_handler), bc
        inc     hl
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      (rt_rp), hl
        ld      hl, 0
        push    bc
        ret

; THROW: HL = n, non-zero (callers test for 0). Does not return.
rt_throw:
        ex      de, hl                  ; DE = n
        ld      hl, (rt_handler)
        ld      a, h
        or      l
        jp      z, rt_uncaught
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      (rt_handler), bc        ; unlink the frame
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl                      ; BC = saved SP
        push    hl
        pop     ix
        ld      l, (ix+0)
        ld      h, (ix+1)               ; HL = return address of CATCH
        inc     ix
        inc     ix
        ld      (rt_rp), ix
        push    hl
        pop     ix
        ld      h, b
        ld      l, c
        ld      sp, hl                  ; data stack as it was at CATCH
        ex      de, hl                  ; TOS = n
        jp      (ix)
