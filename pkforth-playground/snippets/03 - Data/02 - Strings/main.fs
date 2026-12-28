\ A string is two items on the stack: its address and its length.

CREATE BUFFER 40 ALLOT
0 VALUE LENGTH

: ADD ( addr u -- )                     \ at the end of BUFFER
  DUP >R  BUFFER LENGTH + SWAP CMOVE  LENGTH R> + TO LENGTH ;

: UPPER ( char -- char )
  DUP 'a' '{' WITHIN IF 32 - THEN ;

: SHOUT ( addr u -- )  0 ?DO DUP I + C@ UPPER EMIT LOOP DROP ;
: BACKWARDS ( addr u -- )  BEGIN DUP WHILE 1- 2DUP + C@ EMIT REPEAT 2DROP ;

: MAIN ( -- )
  S" pocket" ADD  S"  computer" ADD
  BUFFER LENGTH TYPE CR
  BUFFER LENGTH SHOUT CR
  BUFFER LENGTH BACKWARDS CR
  BUFFER LENGTH 7 /STRING TYPE CR                       \ without its first 7 characters
  BUFFER LENGTH S" put" SEARCH IF TYPE ELSE 2DROP THEN CR
  S" abc" S" abd" COMPARE . CR ;                        \ -1: before, 0: the same, 1: after
