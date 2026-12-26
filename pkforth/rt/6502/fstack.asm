;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround rt_fsget2
;! needs: rt_fplus_0 rt_fstar_0 rt_fslash_0 rt_fint_0
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). zr0 = a, the cell that
; points at the top float. A float there is two cells as 2! stores them, the high one first,
; each low byte first: its bytes are 2, 3, 0 and 1 of the float. They are copied to f_b (the
; top float) and f_a (the one under it), the core of the routine (fadd.asm, fmul.asm,
; fdiv.asm, fint.asm) run, and f_r copied back in place. The caller pops the new TOS. Keeps
; X (in f_x meanwhile).
rt_fsplus:
        jsr     rt_fs2
        jsr     rt_fplus_0
        jmp     rt_fsput2
rt_fsminus:
        jsr     rt_fs2
        lda     f_b+3
        eor     #$80
        sta     f_b+3
        jsr     rt_fplus_0
        jmp     rt_fsput2
rt_fsstar:
        jsr     rt_fs2
        jsr     rt_fstar_0
        jmp     rt_fsput2
rt_fsslash:
        jsr     rt_fs2
        jsr     rt_fslash_0
        jmp     rt_fsput2
rt_fstrunc:
        lda     #0
        beq     rt_fs1
rt_fsfloor:
        lda     #1
        bne     rt_fs1
rt_fsround:
        lda     #2
rt_fs1:
        sta     f_k
        stx     f_x
        jsr     rt_fsp
        ldy     #3                      ; f_a = the top float
rt_fs1_1:
        lda     (zw),y
        ldx     rt_fsord,y
        sta     f_a,x
        dey
        bpl     rt_fs1_1
        jsr     rt_fint_0
        jmp     rt_fsput

rt_fs2:
        stx     f_x
; r1 r2 on the float stack (zr0 = a) -> f_a = r1, f_b = r2; zw = r2's place
rt_fsget2:
        jsr     rt_fsp
        ldy     #7
rt_fsget2_1:
        lda     (zw),y                  ; r2 at zw, r1 at zw+4
        ldx     rt_fsord,y
        sta     f_b,x
        dey
        bpl     rt_fsget2_1
        rts

; zw = the float stack's top (the cell at zr0)
rt_fsp:
        ldy     #0
        lda     (zr0),y
        sta     zw
        iny
        lda     (zr0),y
        sta     zw+1
        rts

; the float stack drops one float (the cell at zr0 += 4), then f_r goes to its top
rt_fsput2:
        clc
        lda     zw
        adc     #4
        sta     zw
        ldy     #0
        sta     (zr0),y
        lda     zw+1
        adc     #0
        sta     zw+1
        iny
        sta     (zr0),y
; f_r at zw
rt_fsput:
        ldy     #3
rt_fsput_1:
        ldx     rt_fsord,y
        lda     f_r,x
        sta     (zw),y
        dey
        bpl     rt_fsput_1
        ldx     f_x
        rts

; byte i of the float stack's top floats is byte rt_fsord[i] of f_b: 2, 3, 0, 1 for the top
; float, then FEh, FFh, FCh, FDh for the one under it, which zero-page,X addressing wraps to
; f_b - 2 ... f_b - 3, the bytes of f_a (4 bytes before f_b)
rt_fsord:
        .byte   2, 3, 0, 1, $FE, $FF, $FC, $FD
