\ CATCH and THROW, ABORT", uncaught THROW.
\ expect text 0 "0 5 -3 7 96"
\ expect text 1 "-2"
\ (a caught ABORT" does not show its message, as in Forth850 and Forth 2012)
\ expect text 2 "ERROR -9"
\ machine only: it ends with an uncaught THROW, which the compile-time evaluator reports as an error
: OK 5 ;
: BAD -3 THROW 1 ;
: NESTED ['] BAD CATCH 10 + ;
: AB ABORT" OOPS" ;
: L0 ['] OK CATCH . . ['] BAD CATCH . 7 . ['] NESTED CATCH DROP 89 + . ;
: L1 CR 1 ['] AB CATCH . ;
: MAIN L0 L1 CR -9 THROW ." NOT HERE" ;
