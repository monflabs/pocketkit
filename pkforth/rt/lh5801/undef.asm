;! provides: rt_undef
;! needs: rt_throw
; A DEFER word used before IS: THROW -256.
rt_undef:
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDI     YH,0FFh
        LDI     YL,0
        JMP     rt_throw
