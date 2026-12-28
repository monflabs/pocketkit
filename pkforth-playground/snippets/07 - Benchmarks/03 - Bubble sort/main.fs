\ Sorts 300 numbers, comparing neighbours again and again.

300 CONSTANT N
CREATE DATA N CELLS ALLOT
VARIABLE SEED

: RND ( -- n )  SEED @ 31421 * 6927 + 32767 AND DUP SEED ! ;
: ITEM ( i -- addr )  CELLS DATA + ;

: SHUFFLE ( -- )  1 SEED !  N 0 DO RND I ITEM ! LOOP ;

: SORT ( -- )
  N 1 DO
    N I - 0 DO
      I ITEM DUP @ OVER CELL+ @         ( addr a b )
      2DUP > IF ROT TUCK ! CELL+ ! ELSE 2DROP DROP THEN
    LOOP
  LOOP ;

: SORTED? ( -- flag )
  TRUE  N 1 DO I 1- ITEM @ I ITEM @ > IF DROP FALSE THEN LOOP ;

: MAIN ( -- )
  SHUFFLE  SORTED? . CR
  SORT  SORTED? . CR
  5 0 DO I ITEM ? LOOP ." ... " N 1- ITEM ? CR ;
