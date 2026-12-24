\ bubble.fs - bubble sort of 300 cells filled by a linear congruential generator, then a
\ checksum that depends on the order: nested DO loops, @ and !, signed compares.
\ expect -15539
\ expect cells=24 -4123553
\ expect cells=32 -1033547907

300 CONSTANT N
CREATE DATA N CELLS ALLOT
VARIABLE SEED

: RND ( -- n ) SEED @ 31421 * 6927 + DUP SEED ! ;
: FILL-DATA 1 SEED !  N 0 DO RND DATA I CELLS + ! LOOP ;
: SORT
  N 1 DO
    N I - 0 DO
      DATA I CELLS + DUP @ OVER CELL+ @ 2DUP > IF
        ROT TUCK ! CELL+ !
      ELSE 2DROP DROP THEN
    LOOP
  LOOP ;
: CHECK ( -- n ) 0 N 0 DO DATA I CELLS + @ I 1+ * XOR LOOP ;

: BENCH ( -- n ) FILL-DATA SORT CHECK ;
