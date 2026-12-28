\ Eight queens on a chessboard, none attacking another: counts all the ways.

8 CONSTANT N
CREATE QUEENS N ALLOT                   \ the column of the queen of each row

: ATTACKS? ( col row other -- flag )    \ does the queen of row "other" attack this square?
  DUP QUEENS + C@                       ( col row other col2 )
  3 PICK - ABS                          ( col row other distance )
  DUP 0= >R  -ROT - ABS =  R> OR  NIP ;

: SAFE? ( col row -- flag )
  DUP 0 ?DO
    2DUP I ATTACKS? IF 2DROP FALSE UNLOOP EXIT THEN
  LOOP 2DROP TRUE ;

: PLACE ( row -- n )                    \ the solutions from this row on
  DUP N = IF DROP 1 EXIT THEN
  0 N 0 DO                              ( row n )
    I 2 PICK SAFE? IF
      I 2 PICK QUEENS + C!
      OVER 1+ RECURSE +
    THEN
  LOOP NIP ;

: MAIN ( -- )  0 PLACE . ." solutions" CR ;
