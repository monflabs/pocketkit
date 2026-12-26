;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround rt_fsget2
;! needs: rt_fa rt_fb rt_fr rt_fst rt_fplus_0 rt_fstar_0 rt_fslash_0 rt_fint_0
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). Y = a, the cell that
; points at the top float. A float there is two cells as 2! stores them, the high one
; first, high bytes first: its 4 bytes are the float's, as the float routines keep it in
; scratch memory. They are copied to rt_fb (the top float) and rt_fa (the one under it),
; the core of the routine (fadd.asm, fmul.asm, fdiv.asm, fint.asm) run, and rt_fr copied
; back in place. The caller pops the new TOS. Changes A, X and Y; keeps U.
rt_fsplus:
        SJP     rt_fsget2
        SJP     rt_fplus_0
        JMP     rt_fsret2
rt_fsminus:
        SJP     rt_fsget2
        LDA     (rt_fb)
        EAI     80h
        STA     (rt_fb)
        SJP     rt_fplus_0
        JMP     rt_fsret2
rt_fsstar:
        SJP     rt_fsget2
        SJP     rt_fstar_0
        JMP     rt_fsret2
rt_fsslash:
        SJP     rt_fsget2
        SJP     rt_fslash_0
        JMP     rt_fsret2
rt_fstrunc:
        LDI     A,0
        BCH     rt_fsint
rt_fsfloor:
        LDI     A,1
        BCH     rt_fsint
rt_fsround:
        LDI     A,2
rt_fsint:
        STA     (rt_fst)                ; the mode
        SJP     rt_fsget1
        SJP     rt_fint_0
        JMP     rt_fsret1

; r1 r2 on the float stack (Y = a) -> rt_fa = r1, rt_fb = r2; rt_fsq = r1's place
rt_fsget2:
        LDA     YH
        STA     (rt_fsa)
        LDA     YL
        STA     (rt_fsa+1)
        LIN     Y
        STA     XH
        LDA     (Y)
        STA     XL                      ; X = r2
        LDI     YH,rt_fb >> 8
        LDI     YL,rt_fb & $FF
        SJP     rt_fscp4
        LDA     XH
        STA     (rt_fsq)
        LDA     XL
        STA     (rt_fsq+1)              ; X = r1
        LDI     YH,rt_fa >> 8
        LDI     YL,rt_fa & $FF
        JMP     rt_fscp4
; r on the float stack (Y = a) -> rt_fa = r; rt_fsq = its place
rt_fsget1:
        LIN     Y
        STA     XH
        LDA     (Y)
        STA     XL
        LDA     XH
        STA     (rt_fsq)
        LDA     XL
        STA     (rt_fsq+1)
        LDI     YH,rt_fa >> 8
        LDI     YL,rt_fa & $FF
        JMP     rt_fscp4
; rt_fsq becomes the top (the float stack drops one float), then rt_fr goes there
rt_fsret2:
        LDA     (rt_fsa)
        STA     YH
        LDA     (rt_fsa+1)
        STA     YL
        LDA     (rt_fsq)
        SIN     Y
        LDA     (rt_fsq+1)
        STA     (Y)
; rt_fr at rt_fsq
rt_fsret1:
        LDA     (rt_fsq)
        STA     YH
        LDA     (rt_fsq+1)
        STA     YL
        LDI     XH,rt_fr >> 8
        LDI     XL,rt_fr & $FF
; 4 bytes from X to Y; X and Y move past them
rt_fscp4:
        LIN     X
        SIN     Y
        LIN     X
        SIN     Y
        LIN     X
        SIN     Y
        LIN     X
        SIN     Y
        RTN

rt_fsa: .block  2                       ; a
rt_fsq: .block  2                       ; where the result goes
