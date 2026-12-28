\ A program is built from small words, each made of the ones before it.

: SQUARED ( n -- n*n )  DUP * ;
: SUM-OF-SQUARES ( a b -- n )  SQUARED SWAP SQUARED + ;

12 CONSTANT DOZEN                       \ a name for a number

: STARS ( n -- )  0 DO '*' EMIT LOOP ;
: LINE ( n -- )  CR STARS ;

: MAIN ( -- )
  3 4 SUM-OF-SQUARES . CR
  DOZEN SQUARED .
  1 LINE  2 LINE  3 LINE  CR ;
