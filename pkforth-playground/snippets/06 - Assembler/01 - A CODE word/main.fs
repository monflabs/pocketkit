\ A loop in machine code. On the Z80, the top of the stack is in HL.

: SUM-TO ( n -- 1+2+...+n )             \ n from 1 to 255
  CODE ( n -- sum )
        ld      b, l
        ld      hl, 0
        ld      d, h
sum_loop:
        ld      e, b
        add     hl, de
        djnz    sum_loop                ; b goes down to 0
  END-CODE ;

: SUM-TO-IN-FORTH ( n -- sum )  0 SWAP 1+ 1 DO I + LOOP ;

: MAIN ( -- )
  100 SUM-TO . CR
  100 SUM-TO-IN-FORTH . CR ;
