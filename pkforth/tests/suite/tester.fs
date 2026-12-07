\ tester.fs - the Hayes test harness (T{ ... -> ... }T), rewritten for pkforth.
\ Same semantics as tester.fr by John Hayes (C) 1995 Johns Hopkins University / APL
\ ("may be distributed freely as long as this copyright notice remains"), but ERROR
\ records the number of the failing test instead of showing the source line with
\ SOURCE, which only exists at compile time. tests/suite.py numbers every test
\ ("#n TESTNO !") and maps the numbers back to source lines.

DECIMAL
VARIABLE #ERRORS  VARIABLE #TESTS  VARIABLE TESTNO
VARIABLE ACTUAL-DEPTH
CREATE ACTUAL-RESULTS 20 CELLS ALLOT
16 CONSTANT #FAILMAX
CREATE FAILED #FAILMAX CELLS ALLOT        \ numbers of the first failing tests

: EMPTY-STACK   \ ( ... -- ) empty the stack: handles an underflowed stack too
   DEPTH ?DUP IF DUP 0< IF NEGATE 0 DO 0 LOOP ELSE 0 DO DROP LOOP THEN THEN ;

: ERROR   \ ( ... -- ) record the current test as failed
   #ERRORS @ #FAILMAX < IF TESTNO @ FAILED #ERRORS @ CELLS + ! THEN
   1 #ERRORS +!
   EMPTY-STACK ;

: T{   \ ( -- )
   1 #TESTS +! ;

: ->   \ ( ... -- ) record depth and contents of the stack
   DEPTH DUP ACTUAL-DEPTH !
   ?DUP IF 0 DO ACTUAL-RESULTS I CELLS + ! LOOP THEN ;

: }T   \ ( ... -- ) compare the stack (expected) with the saved (actual) contents
   DEPTH ACTUAL-DEPTH @ = IF
      DEPTH ?DUP IF
         0 DO
            ACTUAL-RESULTS I CELLS + @
            = 0= IF ERROR LEAVE THEN
         LOOP
      THEN
   ELSE
      ERROR
   THEN ;

: RESET-TESTS   0 #ERRORS !  0 #TESTS ! ;

: REPORT   \ "T n E n" then the numbers of the first failing tests, in decimal
   BASE @ >R DECIMAL
   CR ." T" #TESTS @ . ." E" #ERRORS @ .
   #ERRORS @ #FAILMAX MIN 0 ?DO FAILED I CELLS + @ . LOOP
   R> BASE ! ;
