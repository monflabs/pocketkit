\ CREATE and DOES> make words that define words.

: ARRAY ( n "name" -- )                 \ n cells; then the word itself: ( i -- addr )
  CREATE CELLS ALLOT
  DOES> SWAP CELLS + ;

: COLOUR ( r g b "name" -- )            \ then: ( -- ), print it
  CREATE ROT C, SWAP C, C,
  DOES> 3 0 DO DUP I + C@ 4 .R LOOP DROP ;

5 ARRAY SCORES
255 165 0 COLOUR ORANGE
0 128 128 COLOUR TEAL

: MAIN ( -- )
  5 0 DO I 10 * I SCORES ! LOOP
  3 SCORES @ . CR
  ORANGE CR
  TEAL CR ;
