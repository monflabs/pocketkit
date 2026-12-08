;! provides: rt_prtopen rt_prtemit rt_prtcr
; The printer on the 11-pin port (e.g. the CE-126P), through the ROM (Sharp-PC-G850VS/docs/06,
; 6.5). Only PRT-OPEN can see that there is no printer: the byte routines then return 0.
; Machine-word convention (src/ir/prims.h): argument in HL, result in HL; keep IX.

PRTOPEN equ     0BEB3h                  ; Cy = 1: no printer
PRTBYTE equ     0BCB2h                  ; A = byte
LPTCRLF equ     0BF1Fh

; PRT-OPEN ( -- ior ): 0, or 84h (printer error) when no printer answers
rt_prtopen:
        push    ix
        call    PRTOPEN
        ld      a, 84h
        jr      rt_prt_ior

; PRT-EMIT ( char -- ior )
rt_prtemit:
        ld      a, l
        push    ix
        call    PRTBYTE
        jr      rt_prt_ior

; PRT-CR ( -- ior ): end the line
rt_prtcr:
        push    ix
        call    LPTCRLF
rt_prt_ior:
        pop     ix
        ld      hl, 0
        ret     nc
        ld      l, a
        ret
