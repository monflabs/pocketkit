\ DOUBLE in machine code, eight times: [IF] keeps the one for the target.

CPU-Z80 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        add     hl, hl
  END-CODE ;
[THEN]

CPU-EZ80 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        add     hl, hl                  ; 24 bits here
  END-CODE ;
[THEN]

CPU-68000 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        add.l   d7,d7
  END-CODE ;
[THEN]

CPU-LH5801 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        LDA     YL
        REC                             ; no carry
        ADC     YL
        STA     YL
        LDA     YH
        ADC     YH
        STA     YH
  END-CODE ;
[THEN]

CPU-6502 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        asl     zr0
        rol     zr0+1
  END-CODE ;
[THEN]

CPU-6809 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        aslb
        rola
  END-CODE ;
[THEN]

CPU-8086 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        shl     bx,1
  END-CODE ;
[THEN]

CPU-HD61700 [IF]
: DOUBLE ( n -- 2n )  CODE ( n -- 2n )
        BIUW    $0
  END-CODE ;
[THEN]

[UNDEFINED] DOUBLE [IF]
: DOUBLE ( n -- 2n )  2* ;              \ any other processor: in Forth
[THEN]

: MAIN ( -- )
  1 10 0 DO  DUP .  DOUBLE  LOOP DROP CR ;
