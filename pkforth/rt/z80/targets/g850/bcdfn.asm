;! provides: rt_b_sqr rt_b_sin rt_b_cos rt_b_tan rt_b_asn rt_b_acs rt_b_atn rt_b_ln rt_b_log rt_b_exp rt_b_ten rt_b_cur rt_b_squ rt_b_cub rt_b_rcp rt_b_fact rt_b_rnd rt_b_deg rt_b_dms rt_b_hsn rt_b_hcs rt_b_htn rt_b_ahs rt_b_ahc rt_b_aht rt_b_degree rt_b_radian rt_b_grad
;! needs: rt_b_fn
; BASIC's functions of one number, on the top of the B-stack, the float stack of --float bcd (bcd.asm): far calls to the ROM's
; banks 13h and 02h, with BASIC's results (12 digits, unrounded, as BASIC uses them), and the
; angle unit of the trigonometric functions (DEGREE RADIAN GRAD, as BASIC's statements).

V_SQR      equ     13FF82h
V_SIN      equ     13FF7Fh
V_COS      equ     13FF7Ch
V_TAN      equ     13FF79h
V_ASN      equ     13FF76h
V_ACS      equ     13FF73h
V_ATN      equ     13FF70h
V_LN       equ     13FF91h
V_LOG      equ     13FF8Eh
V_EXP      equ     13FF8Bh
V_TEN      equ     13FF67h
V_CUR      equ     13FF5Eh
V_SQU      equ     13FF61h
V_CUB      equ     13FF88h
V_RCP      equ     13FF64h
V_FACT     equ     13FF6Dh
V_HYP      equ     13FF6Ah
V_RND      equ     02C14Ah
V_DEG      equ     02C0F9h
V_DMSFN    equ     02FEE9h
HYPTOKEN equ    7F0Ah                   ; the function of V_HYP: 8Ah HSN ... 8Fh AHT
ANGLE   equ     7903h                   ; bits 4-6: 10h RAD, 30h GRAD, 60h DEG

rt_b_sqr:
        ld      a, V_SQR >> 16
        ld      hl, V_SQR & 0FFFFh
        jp      rt_b_fn
rt_b_sin:
        ld      a, V_SIN >> 16
        ld      hl, V_SIN & 0FFFFh
        jp      rt_b_fn
rt_b_cos:
        ld      a, V_COS >> 16
        ld      hl, V_COS & 0FFFFh
        jp      rt_b_fn
rt_b_tan:
        ld      a, V_TAN >> 16
        ld      hl, V_TAN & 0FFFFh
        jp      rt_b_fn
rt_b_asn:
        ld      a, V_ASN >> 16
        ld      hl, V_ASN & 0FFFFh
        jp      rt_b_fn
rt_b_acs:
        ld      a, V_ACS >> 16
        ld      hl, V_ACS & 0FFFFh
        jp      rt_b_fn
rt_b_atn:
        ld      a, V_ATN >> 16
        ld      hl, V_ATN & 0FFFFh
        jp      rt_b_fn
rt_b_ln:
        ld      a, V_LN >> 16
        ld      hl, V_LN & 0FFFFh
        jp      rt_b_fn
rt_b_log:
        ld      a, V_LOG >> 16
        ld      hl, V_LOG & 0FFFFh
        jp      rt_b_fn
rt_b_exp:
        ld      a, V_EXP >> 16
        ld      hl, V_EXP & 0FFFFh
        jp      rt_b_fn
rt_b_ten:
        ld      a, V_TEN >> 16
        ld      hl, V_TEN & 0FFFFh
        jp      rt_b_fn
rt_b_cur:
        ld      a, V_CUR >> 16
        ld      hl, V_CUR & 0FFFFh
        jp      rt_b_fn
rt_b_squ:
        ld      a, V_SQU >> 16
        ld      hl, V_SQU & 0FFFFh
        jp      rt_b_fn
rt_b_cub:
        ld      a, V_CUB >> 16
        ld      hl, V_CUB & 0FFFFh
        jp      rt_b_fn
rt_b_rcp:
        ld      a, V_RCP >> 16
        ld      hl, V_RCP & 0FFFFh
        jp      rt_b_fn
rt_b_fact:
        ld      a, V_FACT >> 16
        ld      hl, V_FACT & 0FFFFh
        jp      rt_b_fn
rt_b_rnd:
        ld      a, V_RND >> 16
        ld      hl, V_RND & 0FFFFh
        jp      rt_b_fn
rt_b_deg:
        ld      a, V_DEG >> 16
        ld      hl, V_DEG & 0FFFFh
        jp      rt_b_fn
rt_b_dms:
        ld      a, V_DMSFN >> 16
        ld      hl, V_DMSFN & 0FFFFh
        jp      rt_b_fn
rt_b_hsn:
        ld      a, 8Ah
        jr      rt_b_hyp
rt_b_hcs:
        ld      a, 8Bh
        jr      rt_b_hyp
rt_b_htn:
        ld      a, 8Ch
        jr      rt_b_hyp
rt_b_ahs:
        ld      a, 8Dh
        jr      rt_b_hyp
rt_b_ahc:
        ld      a, 8Eh
        jr      rt_b_hyp
rt_b_aht:
        ld      a, 8Fh
        jr      rt_b_hyp
rt_b_hyp:
        ld      (HYPTOKEN), a
        ld      a, V_HYP >> 16
        ld      hl, V_HYP & 0FFFFh
        jp      rt_b_fn

rt_b_degree:
        ld      b, 60h
        jr      rt_b_angle
rt_b_radian:
        ld      b, 10h
        jr      rt_b_angle
rt_b_grad:
        ld      b, 30h
rt_b_angle:
        ld      a, (ANGLE)
        and     8Fh
        or      b
        ld      (ANGLE), a
        ret
