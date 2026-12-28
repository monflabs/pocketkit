\ DO ... LOOP counts; BEGIN ... UNTIL and BEGIN ... WHILE ... REPEAT test.

: TABLE ( -- )                          \ I is the inner index, J the outer one
  6 1 DO  CR  6 1 DO I J * 4 .R LOOP  LOOP CR ;

: COUNTDOWN ( n -- )
  BEGIN DUP . 1- DUP 0= UNTIL DROP ;

: COLLATZ ( n -- )                      \ halve it, or triple it and add 1, down to 1
  BEGIN DUP 1 > WHILE
    DUP .  DUP 1 AND IF 3 * 1+ ELSE 2/ THEN
  REPEAT . ;

: MAIN ( -- )
  TABLE
  10 COUNTDOWN CR
  0 10 DO I . -2 +LOOP CR
  6 COLLATZ CR ;
