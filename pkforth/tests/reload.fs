\ The removal of reloads (7.1.10) must see every way a variable can change between two
\ reads: a store through a pointer, a byte store into half of it, 2!, MOVE, a call, EXECUTE,
\ and the paths that meet at a label.
\ expect text 0 "5 9 7 1287 2 1 8"
\ (a byte store into a variable and a 2-byte MOVE: with 32-bit cells, high byte first, they
\ change other bytes)
\ expect cells=32 endian=big text 0 "5 9 7 327687 2 1 2"
\ expect cells=16 endian=big text 0 "5 9 7 5 2 1 8"
\ expect text 1 "12 13 30 3 2 1 3"
VARIABLE A  VARIABLE B  2VARIABLE D  VARIABLE P  0 VALUE X  CREATE T 4 CELLS ALLOT
: BUMP 1 A +! ;
: L0 5 A ! A @ .  A P !  9 P @ !  A @ .            \ through a pointer
  7 A !  A @ .  5 A 1+ C!  A @ .                   \ a byte into the high half
  1 2 A 2!  A @ . A CELL+ @ .                      \ 2! over A and the cell after it (B)
  T 8 OVER ! A 2 MOVE A @ . ;                      \ MOVE
: L1 CR 11 A ! A @ DROP BUMP A @ .  ['] BUMP EXECUTE A @ .
  30 TO X X 0< IF 1 TO X THEN X .                  \ both paths reach THEN
  1 2 3 D 2! B ! A @ DROP D @ . D CELL+ @ . B @ .
  3 0 DO I A ! LOOP A @ 1+ . ;
: MAIN L0 L1 ;
