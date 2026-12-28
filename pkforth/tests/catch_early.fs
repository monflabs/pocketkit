\ CATCH and THROW at compile time: each THROW ends the words it leaves, so that any number of
\ them can be caught (the evaluator used to count them as still running, up to its limit of
\ 2000), and the stack is as deep as before the CATCH.
\ expect text 0 "5000 1 7 9"
: T 1 THROW ;
: DEEP ( n -- ) DUP 0= IF T THEN 1- RECURSE ;
: MANY ( -- n ) 0 5000 0 DO ['] T CATCH + LOOP ;
MANY CONSTANT N
7 9 100 ' DEEP CATCH NIP CONSTANT C CONSTANT B CONSTANT A
: MAIN N . C . A . B . ;
