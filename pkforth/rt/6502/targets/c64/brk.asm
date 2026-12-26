;! provides: rt_break
;! needs: rt_throw
; RUN/STOP pressed (STKEY, 91h, which the KERNAL's keyboard scan sets, reads 7Fh; checked on
; backward branches): THROW -28.
rt_break:
        lda     #$E4
        sta     zr0
        lda     #$FF
        sta     zr0+1
        jmp     rt_throw
