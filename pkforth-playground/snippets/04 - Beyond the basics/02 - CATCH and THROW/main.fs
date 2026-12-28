\ THROW ends the words that are running, up to the CATCH that waits for it.

1 CONSTANT TOO-SMALL
2 CONSTANT TOO-LARGE

: CHECK ( n -- n )
  DUP 1 < IF TOO-SMALL THROW THEN
  DUP 10 > IF TOO-LARGE THROW THEN ;

: SHOW ( n -- )  CHECK  ." stars: " 0 DO '*' EMIT LOOP ;

: TRY ( n -- )
  ['] SHOW CATCH                        \ 0 if SHOW ended well, else what was thrown
  CASE
    0 OF ENDOF
    TOO-SMALL OF DROP ." too small" ENDOF
    TOO-LARGE OF DROP ." too large" ENDOF
    THROW                               \ not ours: pass it on
  ENDCASE CR ;

: MAIN ( -- )  3 TRY  0 TRY  42 TRY  5 TRY ;
