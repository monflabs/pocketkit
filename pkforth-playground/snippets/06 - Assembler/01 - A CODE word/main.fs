\ Machine code in a Forth word. On the Z80, the top of the stack is in HL.

: DOUBLE ( n -- 2n )
  CODE ( n -- 2n )
        add     hl, hl          ; twice the top of the stack
  END-CODE ;

: MAIN ( -- )
  1 10 0 DO  DUP .  DOUBLE  LOOP DROP CR ;
