;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz rt_lout rt_lmul rt_lnorm rt_lret rt_lpa rt_lpb rt_lc rt_lu rt_lk rt_ln rt_lbw
;! needs:
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first: with 16-bit cells, low byte first, it is one
; integer of 2n bytes, the lowest first. 1 <= n <= 127. HL = the TOS; the other arguments are
; on the stack, under the return address, which each routine keeps in rt_lret. The result in
; HL. Changes AF, BC, DE and HL; keeps IX and IY and the alternate registers.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        pop     de
        ld      (rt_lret), de
        ld      b, l
        pop     de                      ; b
        pop     hl                      ; a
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
        inc     hl
        djnz    rt_nadd_1
        ld      hl, 0
        rl      l
        jp      rt_lout

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        pop     de
        ld      (rt_lret), de
        ld      b, l
        pop     de                      ; b
        pop     hl                      ; a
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
        inc     hl
        djnz    rt_nsub_1
        ld      hl, 0
        rl      l
        jp      rt_lout

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        pop     de
        ld      (rt_lret), de
        ld      a, l
        ld      (rt_ln), a
        pop     hl
        ld      (rt_lc), hl
        pop     hl
        call    rt_lnorm
        pop     hl
        ld      (rt_lpa), hl
rt_nmuls_1:
        ld      hl, (rt_lpa)
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        call    rt_lmul                 ; DEHL = a[i] * u
        ld      bc, (rt_lc)
        add     hl, bc
        jr      nc, rt_nmuls_2
        inc     de
rt_nmuls_2:
        ld      (rt_lc), de
        ex      de, hl
        ld      hl, (rt_lpa)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        inc     hl
        ld      (rt_lpa), hl
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmuls_1
        ld      hl, (rt_lc)
        jp      rt_lout

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        call    rt_nmul_in
rt_nmuladd_1:
        call    rt_nmul_b               ; DEHL = b[i] * u + c
        ex      de, hl
        ld      bc, (rt_lpa)
        ld      a, (bc)
        add     a, e
        ld      (bc), a
        inc     bc
        ld      a, (bc)
        adc     a, d
        ld      (bc), a
        inc     bc
        ld      (rt_lpa), bc
        jr      nc, rt_nmuladd_2
        inc     hl
rt_nmuladd_2:
        ld      (rt_lc), hl
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmuladd_1
        ld      hl, (rt_lc)
        jp      rt_lout

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        call    rt_nmul_in
        xor     a
        ld      (rt_lbw), a
rt_nmulsub_1:
        call    rt_nmul_b               ; DEHL = b[i] * u + c
        ld      (rt_lc), de
        ex      de, hl
        ld      a, (rt_lbw)
        rra
        ld      bc, (rt_lpa)
        ld      a, (bc)
        sbc     a, e
        ld      (bc), a
        inc     bc
        ld      a, (bc)
        sbc     a, d
        ld      (bc), a
        inc     bc
        ld      (rt_lpa), bc
        ld      a, 0
        rla
        ld      (rt_lbw), a
        ld      hl, rt_ln
        dec     (hl)
        jr      nz, rt_nmulsub_1
        ld      a, (rt_lbw)             ; a[n] - c - the borrow
        rra
        ld      de, (rt_lc)
        ld      a, (bc)
        sbc     a, e
        ld      (bc), a
        inc     bc
        ld      a, (bc)
        sbc     a, d
        ld      (bc), a
        ld      hl, 0
        rl      l
        jp      rt_lout

; The arguments of (N*+) and (N*-), c := 0
rt_nmul_in:
        pop     bc                      ; this routine's return address
        pop     de
        ld      (rt_lret), de
        ld      a, l
        ld      (rt_ln), a
        pop     hl
        call    rt_lnorm
        pop     hl
        ld      (rt_lpb), hl
        pop     hl
        ld      (rt_lpa), hl
        ld      hl, 0
        ld      (rt_lc), hl
        push    bc
        ret
; DEHL := b[i] * u + c, b's pointer moved on
rt_nmul_b:
        ld      hl, (rt_lpb)
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      (rt_lpb), hl
        call    rt_lmul
        ld      bc, (rt_lc)
        add     hl, bc
        ret     nc
        inc     de
        ret

; rt_lu := HL shifted left until its top bit is set, rt_lk := its bits (0 for 0)
rt_lnorm:
        ld      a, 16
rt_lnorm_1:
        bit     7, h
        jr      nz, rt_lnorm_2
        add     hl, hl
        dec     a
        jr      nz, rt_lnorm_1
rt_lnorm_2:
        ld      (rt_lu), hl
        ld      (rt_lk), a
        ret
; DEHL := BC * u, from rt_lnorm: one step for each bit of u (DE the bits of u still to do
; above the high half of the product)
rt_lmul:
        ld      de, (rt_lu)
        ld      hl, 0
        ld      a, (rt_lk)
        or      a
        ret     z
rt_lmul_1:
        add     hl, hl
        rl      e
        rl      d
        jr      nc, rt_lmul_2
        add     hl, bc
        jr      nc, rt_lmul_2
        inc     de
rt_lmul_2:
        dec     a
        jr      nz, rt_lmul_1
        ret

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        pop     de
        ld      (rt_lret), de
        ld      a, l
        add     a, a
        ld      (rt_ln), a              ; 2n bytes
        pop     bc                      ; C = k
        pop     hl
        ld      (rt_lpa), hl
        ld      de, 0
        ld      (rt_lc), de
        ld      a, c
        cp      8
        jr      c, rt_nshl_2
        sub     8                       ; 8 bits or more: one byte up first
        ld      c, a
        push    bc
        ld      a, (rt_ln)
        ld      c, a
        ld      b, 0
        add     hl, bc
        dec     hl                      ; the top byte
        ld      a, (hl)
        ld      (rt_lc), a
        ld      d, h
        ld      e, l
        dec     hl
        dec     c
        jr      z, rt_nshl_1
        lddr
rt_nshl_1:
        xor     a
        ld      (de), a
        pop     bc
rt_nshl_2:
        ld      a, c
        or      a
        jr      z, rt_nshl_4
rt_nshl_3:
        ld      hl, (rt_lpa)
        ld      a, (rt_ln)
        ld      b, a
        or      a
rt_nshl_b:
        rl      (hl)
        inc     hl
        djnz    rt_nshl_b
        ld      hl, rt_lc
        rl      (hl)
        inc     hl
        rl      (hl)
        dec     c
        jr      nz, rt_nshl_3
rt_nshl_4:
        ld      hl, (rt_lc)
        jp      rt_lout

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        pop     de
        ld      (rt_lret), de
        ld      a, l
        add     a, a
        ld      (rt_ln), a              ; 2n bytes
        pop     bc                      ; C = k
        pop     hl
        ld      (rt_lpa), hl
        ld      de, 0
        ld      (rt_lc), de
        ld      a, c
        cp      8
        jr      c, rt_nshr_2
        sub     8                       ; 8 bits or more: one byte down first
        ld      c, a
        push    bc
        ld      a, (hl)
        ld      (rt_lc+1), a
        ld      d, h
        ld      e, l
        inc     hl
        ld      a, (rt_ln)
        dec     a
        jr      z, rt_nshr_1
        ld      c, a
        ld      b, 0
        ldir
rt_nshr_1:
        xor     a
        ld      (de), a
        pop     bc
rt_nshr_2:
        ld      a, c
        or      a
        jr      z, rt_nshr_4
rt_nshr_3:
        ld      hl, (rt_lpa)
        ld      a, (rt_ln)
        ld      e, a
        ld      d, 0
        add     hl, de
        dec     hl                      ; the top byte
        ld      b, a
        or      a
rt_nshr_b:
        rr      (hl)
        dec     hl
        djnz    rt_nshr_b
        ld      hl, rt_lc+1
        rr      (hl)
        dec     hl
        rr      (hl)
        dec     c
        jr      nz, rt_nshr_3
rt_nshr_4:
        ld      hl, (rt_lc)
        jp      rt_lout

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        pop     de
        ld      (rt_lret), de
        add     hl, hl
        dec     hl                      ; 2n - 1: the top byte
        ld      (rt_lc), hl
        pop     de
        add     hl, de
        ex      de, hl                  ; DE = b's top byte
        pop     hl
        ld      bc, (rt_lc)
        add     hl, bc                  ; HL = a's
        ld      b, c
        inc     b                       ; 2n bytes
rt_ncmp_1:
        ld      a, (de)
        cp      (hl)
        jr      nz, rt_ncmp_2
        dec     hl
        dec     de
        djnz    rt_ncmp_1
        ld      hl, 0
        jp      rt_lout
rt_ncmp_2:
        ld      hl, 1                   ; b < a
        jr      c, rt_ncmp_3
        ld      hl, -1
rt_ncmp_3:
        jp      rt_lout

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        pop     de
        ld      (rt_lret), de
        ld      a, l
        ld      (rt_ln), a
        add     hl, hl
        ex      de, hl                  ; DE = 2n
        pop     bc                      ; BC = u
        pop     hl
        add     hl, de
        ld      a, b
        or      a
        jr      z, rt_ndivs_b           ; u < 256: a byte at a time
        ld      (rt_lpa), hl            ; past the top limb
        ld      hl, 0                   ; the remainder
rt_ndivs_1:
        push    hl
        ld      hl, (rt_lpa)
        dec     hl
        ld      d, (hl)
        dec     hl
        ld      e, (hl)
        ld      (rt_lpa), hl
        pop     hl
        ld      a, 16                   ; HLDE / BC, one bit at a time: the quotient in DE
rt_ndivs_2:
        sla     e
        rl      d
        adc     hl, hl
        jr      c, rt_ndivs_3
        sbc     hl, bc
        jr      nc, rt_ndivs_4
        add     hl, bc
        jr      rt_ndivs_5
rt_ndivs_3:
        or      a
        sbc     hl, bc
rt_ndivs_4:
        inc     e
rt_ndivs_5:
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
        jp      rt_lout
; u < 256 in C: H the remainder (below u), each byte through L, the quotient coming in under it
rt_ndivs_b:
        ex      de, hl                  ; DE past the top byte
        ld      a, (rt_ln)
        add     a, a
        ld      (rt_ln), a              ; the bytes
        ld      h, 0
rt_ndivs_b1:
        dec     de
        ld      a, (de)
        ld      l, a
        ld      b, 8
rt_ndivs_b2:
        add     hl, hl
        ld      a, h
        jr      c, rt_ndivs_b4          ; past 255: above u
        sub     c
        jr      c, rt_ndivs_b3          ; below u
        ld      h, a
        inc     l
rt_ndivs_b3:
        djnz    rt_ndivs_b2
        jr      rt_ndivs_b5
rt_ndivs_b4:
        sub     c
        ld      h, a
        inc     l
        djnz    rt_ndivs_b2
rt_ndivs_b5:
        ld      a, l
        ld      (de), a
        ld      a, (rt_ln)
        dec     a
        ld      (rt_ln), a
        jr      nz, rt_ndivs_b1
        ld      l, h
        ld      h, 0
        jp      rt_lout

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        ld      a, h
        or      l
        ld      a, 16
        jr      z, rt_clz_2
        xor     a
rt_clz_1:
        add     hl, hl
        jr      c, rt_clz_2
        inc     a
        jr      rt_clz_1
rt_clz_2:
        ld      l, a
        ld      h, 0
        ret

; the routines' way back, with HL
rt_lout:
        ld      de, (rt_lret)
        push    de
        ret

rt_lret: defw    0                      ; the caller's return address
rt_lpa: defw    0                       ; a limb of a
rt_lpb: defw    0                       ; a limb of b
rt_lc:  defw    0                       ; the limb carried
rt_lu:  defw    0                       ; u, its top bit at the top
rt_lk:  defb    0                       ; u's bits
rt_ln:  defb    0                       ; the limbs (or bytes) left
rt_lbw: defb    0                       ; the borrow of (N*-)
