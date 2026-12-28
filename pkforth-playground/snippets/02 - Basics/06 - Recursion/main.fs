\ RECURSE calls the word being defined.

: FACTORIAL ( n -- n! )
  DUP 2 < IF DROP 1 ELSE DUP 1- RECURSE * THEN ;

: GCD ( a b -- gcd )
  ?DUP IF TUCK MOD RECURSE THEN ;

: MOVE-DISK ( from to -- )  SWAP . ." -> " . CR ;

: HANOI ( n from to -- )                \ the third peg is 6 - from - to
  2 PICK 0= IF 2DROP DROP EXIT THEN
  2 PICK 1-  2 PICK  6 OVER - 3 PICK -  RECURSE
  2DUP MOVE-DISK
  ROT 1-  -ROT  DUP >R +  6 SWAP -  R>  RECURSE ;

: MAIN ( -- )
  7 FACTORIAL . CR
  48 36 GCD . CR
  3 1 3 HANOI ;
