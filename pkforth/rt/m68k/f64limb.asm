;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz
;! needs:
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each in a 32-bit cell (high word 0): a limb
; is its cell's low word, at 2(cell). 1 <= n <= 65536. D7 = the TOS, (A6) the cell under it,
; 4(A6) the next...; the result in D7. MULU and DIVU work on limbs. Changes D0-D6, A0 and A1.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        move.l  (a6)+,a1                ; b
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
        moveq   #0,d1
rt_nadd_1:
        move.l  (a0),d0
        add.l   (a1)+,d0
        add.l   d1,d0
        move.w  d0,2(a0)
        addq.l  #4,a0
        clr.w   d0
        swap    d0
        move.l  d0,d1
        dbra    d7,rt_nadd_1
        move.l  d1,d7
        rts

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        move.l  (a6)+,a1                ; b
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
        moveq   #0,d1
rt_nsub_1:
        move.l  (a0),d0
        sub.l   (a1)+,d0
        sub.l   d1,d0
        move.w  d0,2(a0)
        addq.l  #4,a0
        clr.w   d0
        swap    d0
        neg.w   d0                      ; 1 if it went below 0
        move.l  d0,d1
        dbra    d7,rt_nsub_1
        move.l  d1,d7
        rts

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        move.l  (a6)+,d1                ; c
        move.l  (a6)+,d3                ; u
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
rt_nmuls_1:
        move.w  2(a0),d0
        mulu.w  d3,d0
        add.l   d1,d0
        move.w  d0,2(a0)
        addq.l  #4,a0
        clr.w   d0
        swap    d0
        move.l  d0,d1
        dbra    d7,rt_nmuls_1
        move.l  d1,d7
        rts

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        move.l  (a6)+,d3                ; u
        move.l  (a6)+,a1                ; b
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
        moveq   #0,d1
rt_nmuladd_1:
        move.w  2(a1),d0
        mulu.w  d3,d0
        add.l   (a0),d0
        add.l   d1,d0
        move.w  d0,2(a0)
        addq.l  #4,a0
        addq.l  #4,a1
        clr.w   d0
        swap    d0
        move.l  d0,d1
        dbra    d7,rt_nmuladd_1
        move.l  d1,d7
        rts

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        move.l  (a6)+,d3                ; u
        move.l  (a6)+,a1                ; b
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
        moveq   #0,d1                   ; the limb carried by the product
        moveq   #0,d4                   ; the borrow
        moveq   #0,d6
rt_nmulsub_1:
        move.w  2(a1),d0
        mulu.w  d3,d0
        add.l   d1,d0                   ; b[i] * u + c
        move.l  (a0),d5
        move.w  d0,d6
        sub.l   d6,d5
        sub.l   d4,d5
        move.w  d5,2(a0)
        clr.w   d5
        swap    d5
        neg.w   d5
        move.l  d5,d4
        clr.w   d0
        swap    d0
        move.l  d0,d1
        addq.l  #4,a0
        addq.l  #4,a1
        dbra    d7,rt_nmulsub_1
        move.l  (a0),d5                 ; a[n] - c - the borrow
        sub.l   d1,d5
        sub.l   d4,d5
        move.w  d5,2(a0)
        moveq   #0,d7
        tst.l   d5
        bpl.s   rt_nmulsub_2
        moveq   #1,d7
rt_nmulsub_2:
        rts

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        move.l  (a6)+,d3                ; k
        move.l  (a6)+,a0                ; a
        subq.w  #1,d7
        moveq   #0,d1
rt_nshl_1:
        move.l  (a0),d0
        lsl.l   d3,d0
        or.l    d1,d0
        move.w  d0,2(a0)
        addq.l  #4,a0
        clr.w   d0
        swap    d0
        move.l  d0,d1
        dbra    d7,rt_nshl_1
        move.l  d1,d7
        rts

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        moveq   #16,d3
        sub.l   (a6)+,d3                ; 16 - k
        move.l  (a6)+,a0                ; a
        move.l  d7,d0
        lsl.l   #2,d0
        add.l   d0,a0                   ; past the top limb
        subq.w  #1,d7
        moveq   #0,d1
rt_nshr_1:
        move.l  -(a0),d0
        lsl.l   d3,d0                   ; the limb >> k in the high word, the bits out in the low
        move.l  d0,d2
        swap    d2
        or.w    d1,d2
        move.w  d2,2(a0)
        move.w  d0,d1
        dbra    d7,rt_nshr_1
        moveq   #0,d7
        move.w  d1,d7
        rts

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        move.l  (a6)+,a1                ; b
        move.l  (a6)+,a0                ; a
        move.l  d7,d0
        lsl.l   #2,d0
        add.l   d0,a0
        add.l   d0,a1
        subq.w  #1,d7
rt_ncmp_1:
        move.l  -(a0),d0
        cmp.l   -(a1),d0
        bne.s   rt_ncmp_2
        dbra    d7,rt_ncmp_1
        moveq   #0,d7
        rts
rt_ncmp_2:
        bhi.s   rt_ncmp_3
        moveq   #-1,d7
        rts
rt_ncmp_3:
        moveq   #1,d7
        rts

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        move.l  (a6)+,d3                ; u
        move.l  (a6)+,a0                ; a
        move.l  d7,d0
        lsl.l   #2,d0
        add.l   d0,a0                   ; past the top limb
        subq.w  #1,d7
        moveq   #0,d1                   ; the remainder
rt_ndivs_1:
        subq.l  #4,a0
        move.l  d1,d0
        swap    d0
        move.w  2(a0),d0                ; remainder * 2^16 + the limb
        divu.w  d3,d0                   ; the remainder in the high word, the quotient in the low
        move.w  d0,2(a0)
        clr.w   d0
        swap    d0
        move.l  d0,d1
        dbra    d7,rt_ndivs_1
        move.l  d1,d7
        rts

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        moveq   #16,d0
        tst.w   d7
        beq.s   rt_clz_2
        moveq   #0,d0
rt_clz_1:
        btst    #15,d7
        bne.s   rt_clz_2
        add.w   d7,d7
        addq.l  #1,d0
        bra.s   rt_clz_1
rt_clz_2:
        move.l  d0,d7
        rts
