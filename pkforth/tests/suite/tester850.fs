\ tester850.fs - the Hayes test harness (T{ ... -> ... }T) for Forth850 on rt850 (tests/f850.py).
\ Same semantics as tester.fr by John Hayes (C) 1995 Johns Hopkins University / APL
\ ("may be distributed freely as long as this copyright notice remains"). ERROR records
\ the source line of the failing test (f850.py stores it at $7002) in the list at $7200,
\ and T{ counts the tests at $7008, where f850.py reads them back.
DECIMAL
VARIABLE ACTUAL-DEPTH
CREATE ACTUAL-RESULTS 32 CELLS ALLOT
: EMPTY-STACK DEPTH ?DUP IF DUP 0< IF NEGATE 0 DO 0 LOOP ELSE 0 DO DROP LOOP THEN THEN ;
: ERROR ( ... -- ) $7200 @ 200 < IF $7002 @ $7200 @ CELLS $7202 + ! THEN 1 $7200 +! EMPTY-STACK ;
: T{ 1 $7008 +! ;
: -> DEPTH DUP ACTUAL-DEPTH ! ?DUP IF 0 DO ACTUAL-RESULTS I CELLS + ! LOOP THEN ;
: }T DEPTH ACTUAL-DEPTH @ = IF DEPTH ?DUP IF 0 DO ACTUAL-RESULTS I CELLS + @ = 0= IF ERROR LEAVE THEN LOOP THEN ELSE ERROR THEN ;
VARIABLE #ERRORS  VARIABLE #TESTS
: RESET-TESTS 0 #ERRORS ! 0 #TESTS ! ;
: TESTING 0 PARSE 2DROP ;
\ names of Jackson's errorreport.fth, used at the end of each test file
: SET-ERROR-COUNT DROP ;
0 CONSTANT CORE-ERRORS  0 CONSTANT CORE-EXT-ERRORS  0 CONSTANT DOUBLE-ERRORS
0 CONSTANT EXCEPTION-ERRORS  0 CONSTANT STRING-ERRORS
