;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz rt_lmul rt_lmid rt_ladd rt_lin rt_lb rt_lpa rt_lpb rt_lp rt_lc rt_lu rt_ln rt_lbw rt_lk
;! needs:
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each in a 24-bit cell (low byte first, the top
; byte 0). 1 <= n <= 255. HL = the TOS, (IX+0) the cell under it, (IX+3) the next... The
; result in HL. A product of two limbs is four MLT (8 x 8 bits). Changes AF, BC, DE, HL and IY;
; keeps IX (moved past the arguments).

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        ld      b, l
        ld      de, (ix+0)              ; b
        ld      hl, (ix+3)              ; a
        lea     ix, ix+6
        or      a
rt_nadd_1:
        ld      a, (de)
        adc     a, (hl)
        ld      (hl), a
        inc     de
        inc     hl
        ld      a, (de)
        adc     a, (hl)
        ld      (hl), a
        inc     de
        inc     de
        inc     hl
        inc     hl
        djnz    rt_nadd_1
        ld      hl, 0
        rl      l
        ret

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        ld      b, l
        ld      de, (ix+0)              ; b
        ld      hl, (ix+3)              ; a
        lea     ix, ix+6
        or      a
rt_nsub_1:
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     de
        inc     hl
        ld      a, (de)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     de
        inc     de
        inc     hl
        inc     hl
        djnz    rt_nsub_1
        ld      hl, 0
        rl      l
        ret

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        ld      a, l
        ld      (rt_ln), a
        ld      hl, (ix+0)
        ld      (rt_lc), hl
        ld      hl, (ix+3)
        ld      (rt_lu), hl
        ld      hl, (ix+6)
        ld      (rt_lpa), hl
        lea     ix, ix+9
rt_nmuls_1:
        ld      hl, (rt_lpa)
        ld      de, (hl)
        call    rt_lmul                 ; rt_lp = a[i] * u
        ld      de, (rt_lc)
        call    rt_ladd
        ld      hl, (rt_lpa)
        ld      a, (rt_lp)
        ld      (hl), a
        inc     hl
        ld      a, (rt_lp+1)
        ld      (hl), a
        inc     hl
        inc     hl
        ld      (rt_lpa), hl
        ld      hl, (rt_lp+2)
        ld      (rt_lc), hl
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmuls_1
        ld      hl, (rt_lc)
        ret

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        call    rt_lin
rt_nmuladd_1:
        call    rt_lb                   ; rt_lp = b[i] * u + c
        ld      hl, (rt_lpa)
        ld      de, (hl)
        call    rt_ladd
        ld      hl, (rt_lpa)
        ld      a, (rt_lp)
        ld      (hl), a
        inc     hl
        ld      a, (rt_lp+1)
        ld      (hl), a
        inc     hl
        inc     hl
        ld      (rt_lpa), hl
        ld      hl, (rt_lp+2)
        ld      (rt_lc), hl
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmuladd_1
        ld      hl, (rt_lc)
        ret

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        call    rt_lin
        xor     a
        ld      (rt_lbw), a
rt_nmulsub_1:
        call    rt_lb                   ; rt_lp = b[i] * u + c
        ld      a, (rt_lbw)
        rra
        ld      hl, (rt_lpa)
        ld      a, (rt_lp)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     hl
        ld      a, (rt_lp+1)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     hl
        inc     hl
        ld      (rt_lpa), hl
        ld      a, 0
        rla
        ld      (rt_lbw), a
        ld      hl, (rt_lp+2)
        ld      (rt_lc), hl
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmulsub_1
        ld      a, (rt_lbw)             ; a[n] - c - the borrow
        rra
        ld      hl, (rt_lpa)
        ld      a, (rt_lc)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        inc     hl
        ld      a, (rt_lc+1)
        ld      c, a
        ld      a, (hl)
        sbc     a, c
        ld      (hl), a
        ld      hl, 0
        rl      l
        ret

; the arguments of (N*+) and (N*-), c := 0
rt_lin:
        ld      a, l
        ld      (rt_ln), a
        ld      hl, (ix+0)
        ld      (rt_lu), hl
        ld      hl, (ix+3)
        ld      (rt_lpb), hl
        ld      hl, (ix+6)
        ld      (rt_lpa), hl
        lea     ix, ix+9
        ld      hl, 0
        ld      (rt_lc), hl
        ret
; rt_lp := b[i] * u + c, b's pointer moved on
rt_lb:
        ld      hl, (rt_lpb)
        ld      de, (hl)
        inc     hl
        inc     hl
        inc     hl
        ld      (rt_lpb), hl
        call    rt_lmul
        ld      de, (rt_lc)
        jr      rt_ladd

; rt_lp := DE * u, 32 bits (D, E and rt_lu's two bytes)
rt_lmul:
        ld      a, (rt_lu)
        ld      b, a
        ld      c, e
        mlt     bc                      ; low x low
        ld      a, c
        ld      (rt_lp), a
        ld      a, b
        ld      (rt_lp+1), a
        ld      a, (rt_lu+1)
        ld      b, a
        ld      c, d
        mlt     bc                      ; high x high
        ld      a, c
        ld      (rt_lp+2), a
        ld      a, b
        ld      (rt_lp+3), a
        ld      a, (rt_lu+1)
        ld      b, a
        ld      c, e
        mlt     bc                      ; low x high
        call    rt_lmid
        ld      a, (rt_lu)
        ld      b, a
        ld      c, d
        mlt     bc                      ; high x low
; rt_lp += BC * 256
rt_lmid:
        ld      hl, rt_lp+1
        ld      a, (hl)
        add     a, c
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, b
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        ret
; rt_lp += DE's 16 bits
rt_ladd:
        ld      hl, rt_lp
        ld      a, (hl)
        add     a, e
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, d
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        adc     a, 0
        ld      (hl), a
        ret

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        ld      a, l
        ld      (rt_ln), a
        ld      a, (ix+0)
        ld      (rt_lk), a
        ld      hl, (ix+3)
        ld      (rt_lpa), hl
        lea     ix, ix+6
        ld      de, 0                   ; out
        cp      8
        jr      c, rt_nshl_2
        sub     8                       ; 8 bits or more: one byte up first
        ld      (rt_lk), a
        ld      a, (rt_ln)
        ld      b, a
        xor     a                       ; the byte that comes in
rt_nshl_1:
        ld      c, (hl)
        ld      (hl), a
        inc     hl
        ld      a, (hl)
        ld      (hl), c
        inc     hl
        inc     hl
        djnz    rt_nshl_1
        ld      e, a                    ; the top byte out
rt_nshl_2:
        ld      a, (rt_lk)
        or      a
        jr      z, rt_nshl_4
        ld      c, a
rt_nshl_3:
        ld      hl, (rt_lpa)
        ld      a, (rt_ln)
        ld      b, a
        or      a
rt_nshl_b:
        rl      (hl)
        inc     hl
        rl      (hl)
        inc     hl
        inc     hl
        djnz    rt_nshl_b
        rl      e
        rl      d
        dec     c
        jr      nz, rt_nshl_3
rt_nshl_4:
        ld      hl, 0
        ld      l, e
        ld      h, d
        ret

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        ld      a, l
        ld      (rt_ln), a
        ld      b, a
        ld      de, 0
        ld      e, a
        ld      hl, 0
        add     hl, de
        add     hl, de
        add     hl, de
        ld      de, (ix+3)
        add     hl, de
        dec     hl
        dec     hl                      ; the top limb's high byte
        ld      (rt_lpa), hl
        ld      a, (ix+0)
        lea     ix, ix+6
        ld      de, 0                   ; out
        cp      8
        jr      c, rt_nshr_2
        sub     8                       ; 8 bits or more: one byte down first
        push    af
        xor     a                       ; the byte that comes in
rt_nshr_1:
        ld      c, (hl)
        ld      (hl), a
        dec     hl
        ld      a, (hl)
        ld      (hl), c
        dec     hl
        dec     hl
        djnz    rt_nshr_1
        ld      d, a                    ; the low byte out
        pop     af
rt_nshr_2:
        or      a
        jr      z, rt_nshr_4
        ld      c, a
rt_nshr_3:
        ld      hl, (rt_lpa)
        ld      a, (rt_ln)
        ld      b, a
        or      a
rt_nshr_b:
        rr      (hl)
        dec     hl
        rr      (hl)
        dec     hl
        dec     hl
        djnz    rt_nshr_b
        rr      d
        rr      e
        dec     c
        jr      nz, rt_nshr_3
rt_nshr_4:
        ld      hl, 0
        ld      l, e
        ld      h, d
        ret

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        ld      b, l
        ld      de, 0
        ld      e, l
        ld      hl, 0
        add     hl, de
        add     hl, de
        add     hl, de
        dec     hl
        dec     hl                      ; the top limb's high byte
        push    hl
        ld      de, (ix+0)
        add     hl, de
        ex      de, hl                  ; DE = b's
        pop     hl
        push    de
        ld      de, (ix+3)
        add     hl, de                  ; HL = a's
        pop     de
        lea     ix, ix+6
rt_ncmp_1:
        ld      a, (de)
        cp      (hl)
        jr      nz, rt_ncmp_2
        dec     hl
        dec     de
        ld      a, (de)
        cp      (hl)
        jr      nz, rt_ncmp_2
        dec     hl
        dec     hl
        dec     de
        dec     de
        djnz    rt_ncmp_1
        ld      hl, 0
        ret
rt_ncmp_2:
        ld      hl, 1                   ; b < a
        ret     c
        ld      hl, -1
        ret

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        ld      a, l
        ld      (rt_ln), a
        ld      de, 0
        ld      e, a
        ld      hl, 0
        add     hl, de
        add     hl, de
        add     hl, de
        ld      de, (ix+3)
        add     hl, de
        ld      (rt_lpa), hl            ; past the top limb
        ld      bc, (ix+0)              ; u
        lea     ix, ix+6
        ld      a, b
        or      a
        jr      z, rt_ndivs_b           ; u < 256: a byte at a time
        ld      hl, 0                   ; the remainder, below 2^17 in HL's 24 bits
rt_ndivs_1:
        push    hl
        ld      hl, (rt_lpa)
        dec     hl
        dec     hl
        dec     hl
        ld      (rt_lpa), hl
        ld      de, (hl)
        pop     hl
        ld      a, 16                   ; HLDE / BC, one bit at a time: the quotient in DE
rt_ndivs_2:
        sla     e
        rl      d
        adc     hl, hl
        or      a
        sbc     hl, bc
        jr      nc, rt_ndivs_3
        add     hl, bc
        jr      rt_ndivs_4
rt_ndivs_3:
        inc     e
rt_ndivs_4:
        dec     a
        jr      nz, rt_ndivs_2
        push    hl
        ld      hl, (rt_lpa)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      hl, rt_ln
        dec     (hl)
        pop     hl
        jr      nz, rt_ndivs_1
        ret
; u < 256 in C: A the remainder (below u), each byte through E, the quotient coming in under it
rt_ndivs_b:
        ld      hl, (rt_lpa)
        xor     a
rt_ndivs_b1:
        dec     hl
        dec     hl
        call    rt_ndivs_b3             ; the limb's high byte
        dec     hl
        call    rt_ndivs_b3             ; its low byte
        ld      e, a
        ld      a, (rt_ln)
        dec     a
        ld      (rt_ln), a
        ld      a, e
        jr      nz, rt_ndivs_b1
        ld      hl, 0
        ld      l, a
        ret
rt_ndivs_b3:
        ld      e, (hl)
        ld      b, 8
rt_ndivs_b4:
        sla     e
        rla
        jr      c, rt_ndivs_b5          ; past 255: above u
        cp      c
        jr      c, rt_ndivs_b6          ; below u
rt_ndivs_b5:
        sub     c
        inc     e
rt_ndivs_b6:
        djnz    rt_ndivs_b4
        ld      (hl), e
        ret

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        ld      a, h
        or      l
        ld      a, 16
        jr      z, rt_clz_2
        xor     a
rt_clz_1:
        bit     7, h
        jr      nz, rt_clz_2
        add     hl, hl
        inc     a
        jr      rt_clz_1
rt_clz_2:
        ld      hl, 0
        ld      l, a
        ret

rt_lpa: defs    3                       ; a limb of a
rt_lpb: defs    3                       ; a limb of b
rt_lp:  defs    6                       ; a product, 4 bytes then two 0s
rt_lc:  defs    3                       ; the limb carried
rt_lu:  defs    3                       ; u
rt_ln:  defb    0                       ; the limbs left
rt_lbw: defb    0                       ; the borrow of (N*-)
rt_lk:  defb    0                       ; the bits of a shift
