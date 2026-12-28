VARIABLE TOTAL                          \ one cell
0 VALUE COUNTER                         \ a value: its name reads it, TO changes it
CREATE PRIMES  2 , 3 , 5 , 7 , 11 ,     \ five cells, filled by the compiler
CREATE SQUARES 10 CELLS ALLOT           \ ten cells, to be filled

: PRIME ( i -- n )  CELLS PRIMES + @ ;
: SQUARE ( i -- addr )  CELLS SQUARES + ;

: MAIN ( -- )
  0 TOTAL !
  5 0 DO  I PRIME TOTAL +!  LOOP
  ." The sum of the first five primes is " TOTAL @ . CR
  10 0 DO  I I * I SQUARE !  LOOP
  10 0 DO  I SQUARE ?  LOOP CR
  10 0 DO  I SQUARE @ 20 > IF COUNTER 1+ TO COUNTER THEN  LOOP
  COUNTER . ." of them are over 20" CR ;
