\ IF takes a flag from the stack: 0 is false, anything else is true.

: SIGN. ( n -- )
  DUP 0< IF  DROP ." negative"
  ELSE  0= IF ." zero" ELSE ." positive" THEN
  THEN ;

: DAYS ( month -- days )                \ of a year of 365 days
  CASE
    2 OF 28 ENDOF
    4 OF 30 ENDOF   6 OF 30 ENDOF
    9 OF 30 ENDOF  11 OF 30 ENDOF
    31 SWAP                             \ the others; ENDCASE drops the month
  ENDCASE ;

: TEEN? ( age -- flag )  13 20 WITHIN ;

: MAIN ( -- )
  -5 SIGN. CR  0 SIGN. CR  5 SIGN. CR
  13 1 DO I DAYS . LOOP CR
  12 TEEN? .  13 TEEN? .  19 TEEN? .  20 TEEN? . CR ;
