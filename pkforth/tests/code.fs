\ CODE ... END-CODE: blocks in a definition, entered and left with the stack as between words
\ (taking items, leaving more or fewer, in a DO loop, in a word that is inlined), calling a
\ routine of global code (CODE outside definitions) and reading its table; a block that
\ defines a label, in a word used twice (so never inlined); empty blocks in a recursive word,
\ in the branches of an IF and at the end of a word (no tail jump); one body for each
\ processor, chosen by [IF].
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ machine only: CODE blocks run only on the machine
\ expect text 0 "10 42 300 7"
\ expect text 1 "0 2 4 6 8 0"
\ expect text 2 "2 3 120 -1 1 0 7"

CPU-Z80 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        jr      z80_skip
        nop
z80_skip:
        inc     hl
  END-CODE ;
CODE
my_double:                      ; the TOS times 2
        add     hl, hl
        ret
my_table:
        defw    100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        pop     de
        add     hl, de
        pop     de
        add     hl, de
        pop     de
        add     hl, de
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        call    my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        add     hl, hl
        ld      de, my_table
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        push    hl
        ld      hl, 7
  END-CODE ;
[THEN]

CPU-EZ80 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        jr      ez80_skip
        nop
ez80_skip:
        inc     hl
  END-CODE ;
CODE
my_double:
        add     hl, hl
        ret
my_table:
        dw24    100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        ld      de, (ix+0)
        add     hl, de
        ld      de, (ix+3)
        add     hl, de
        ld      de, (ix+6)
        add     hl, de
        lea     ix, ix+9
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        call    my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        push    hl
        pop     de
        add     hl, hl
        add     hl, de
        ld      de, my_table
        add     hl, de
        ld      hl, (hl)
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        lea     ix, ix-3
        ld      (ix+0), hl
        ld      hl, 7
  END-CODE ;
[THEN]

CPU-68000 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        bra.s   m68k_skip
        nop
m68k_skip:
        addq.l  #1,d7
  END-CODE ;
CODE
my_double:
        add.l   d7,d7
        rts
my_table:
        dc.l    100,200,300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        add.l   (a6)+,d7
        add.l   (a6)+,d7
        add.l   (a6)+,d7
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        jsr     my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        lea     my_table(pc),a0
        add.l   d7,d7
        add.l   d7,d7
        adda.l  d7,a0
        move.l  (a0),d7
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        move.l  d7,-(a6)
        moveq   #7,d7
  END-CODE ;
[THEN]

CPU-LH5801 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        BCH     lh_skip
        NOP
lh_skip:
        INC     Y
  END-CODE ;
CODE
my_double:
        LDA     YL
        REC
        ADC     YL
        STA     YL
        LDA     YH
        ADC     YH
        STA     YH
        RTN
my_table:
        .word   100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        DEC     U
        LDE     U
        REC
        ADC     YL
        STA     YL
        LDA     (U)
        ADC     YH
        STA     YH
        DEC     U
        LDE     U
        REC
        ADC     YL
        STA     YL
        LDA     (U)
        ADC     YH
        STA     YH
        DEC     U
        LDE     U
        REC
        ADC     YL
        STA     YL
        LDA     (U)
        ADC     YH
        STA     YH
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        SJP     my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        SJP     my_double
        LDI     XH,my_table >> 8
        LDI     XL,my_table & $FF
        LDA     YL
        REC
        ADC     XL
        STA     XL
        LDA     YH
        ADC     XH
        STA     XH
        LIN     X
        STA     YH
        LDA     (X)
        STA     YL
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDI     YH,0
        LDI     YL,7
  END-CODE ;
[THEN]

CPU-6502 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        jmp     m65_skip
        nop
m65_skip:
        inc     zr0
        bne     m65_done
        inc     zr0+1
m65_done:
  END-CODE ;
CODE
my_double:
        asl     zr0
        rol     zr0+1
        rts
my_table:
        .word   100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        clc
        lda     zr0
        adc     rt_dlo,x
        sta     zr0
        lda     zr0+1
        adc     rt_dhi,x
        sta     zr0+1
        inx
        clc
        lda     zr0
        adc     rt_dlo,x
        sta     zr0
        lda     zr0+1
        adc     rt_dhi,x
        sta     zr0+1
        inx
        clc
        lda     zr0
        adc     rt_dlo,x
        sta     zr0
        lda     zr0+1
        adc     rt_dhi,x
        sta     zr0+1
        inx
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        jsr     my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        jsr     my_double
        clc
        lda     zr0
        adc     #my_table & $FF
        sta     zw
        lda     zr0+1
        adc     #my_table >> 8
        sta     zw+1
        ldy     #0
        lda     (zw),y
        sta     zr0
        iny
        lda     (zw),y
        sta     zr0+1
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        lda     #7
        sta     zr0
        lda     #0
        sta     zr0+1
  END-CODE ;
[THEN]

CPU-6809 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        bra     m09_skip
        nop
m09_skip:
        addd    #1
  END-CODE ;
CODE
my_double:
        aslb
        rola
        rts
my_table:
        fdb     100,200,300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        addd    ,u++
        addd    ,u++
        addd    ,u++
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        jsr     my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        aslb
        rola
        ldx     #my_table
        ldd     d,x
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        pshu    d
        ldd     #7
  END-CODE ;
[THEN]

CPU-8086 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        jmp     short x86_skip
        nop
x86_skip:
        inc     bx
  END-CODE ;
CODE
my_double:
        shl     bx,1
        ret
my_table:                       ; in the code: read through CS
        dw      100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        lodsw
        add     bx,ax
        lodsw
        add     bx,ax
        lodsw
        add     bx,ax
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        call    my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        shl     bx,1
        mov     bx,[cs:bx+my_table]
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        dec     si
        dec     si
        mov     [si],bx
        mov     bx,7
  END-CODE ;
[THEN]

CPU-HD61700 [IF]
: BUMP ( n -- n+1 )  CODE ( n -- n+1 )
        JR      hd_skip
        NOP
hd_skip:
        ADW     $0,$30
  END-CODE ;
CODE
my_double:
        BIUW    $0
        RTN
my_table:
        DW      100, 200, 300
END-CODE
: ADD4 ( a b c d -- n )
  CODE ( a b c d -- n )
        PPUM    $2,6
        ADW     $0,$2
        ADW     $0,$4
        ADW     $0,$6
  END-CODE ;
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        CAL     my_double
  END-CODE ;
: TABLE@ ( i -- n )
  CODE ( i -- n )
        BIUW    $0
        LDW     $2,my_table
        ADW     $0,$2
        LDW     $0,($0)
  END-CODE ;
: SEVEN ( -- 7 )
  CODE ( -- n )
        PHUW    $1
        LDW     $0,7
  END-CODE ;
[THEN]

: E0 ( -- )  CODE ( -- )
  END-CODE ;
: E1 ( x -- x )  CODE ( x -- x )
  END-CODE ;
: FACT ( n -- n! )  DUP 2 < IF DROP 1 EXIT THEN  E1 DUP 1- RECURSE * E1 ;
: SIGN ( n -- s )  DUP 0< IF E0 DROP -1 ELSE E1 0> 1 AND THEN ;
: LAST ( a b -- b )  NIP E1 ;

: MAIN
  1 2 3 4 ADD4 .  21 TWICE .  2 TABLE@ .  SEVEN . CR
  5 0 DO I TWICE . LOOP  DEPTH . CR
  1 BUMP .  2 BUMP .  5 FACT .  -9 SIGN .  9 SIGN .  0 SIGN .  6 7 LAST . ;
