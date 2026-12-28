\ BEGIN ... WHILE ... REPEAT with the test at the loop's end, ?DUP before IF and WHILE, a call that
\ ends a branch of a word, and the doubles' D0= D0< S>D DABS in registers (src/gen/loops.c).
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ expect text 0 "30 4900 720 4950"
\ expect text 1 "11 5 22 7 5 6 12 48 6"
\ expect text 2 "9 7 18 8 8"
\ expect text 3 "11 -1 0 0 -1 0 -1 0"
\ expect text 4 "5 5 -7 7 0 0"
\ expect text 5 "1 1 6 77 2"
CREATE S1 40 ALLOT
VARIABLE X  VARIABLE V  VARIABLE D 1 CELLS ALLOT
: LEN ( a -- n ) DUP BEGIN DUP C@ WHILE 1+ REPEAT SWAP - ;
: ISQ ( n -- r ) 0 BEGIN 2DUP DUP * SWAP U> 0= WHILE 1+ REPEAT NIP 1- ;
: TWO ( n -- ) BEGIN DUP 0 > WHILE DUP 3 AND WHILE 1- REPEAT DUP X +! THEN DROP ;  \ two WHILEs
: L0 S1 30 65 FILL 0 S1 30 + C! S1 LEN .  0 50 0 DO I I * ISQ 4 * + LOOP .  0 X ! 40 0 DO I TWO LOOP X @ .
    0 0 BEGIN DUP 100 < WHILE SWAP OVER + SWAP 1+ REPEAT DROP . ;
: Q1 ?DUP 0= IF 11 ELSE 22 THEN ;
: G1 BEGIN ?DUP 0= 0= WHILE TUCK MOD REPEAT ;
: G2 BEGIN ?DUP WHILE V @ OVER + V ! TUCK MOD REPEAT ;
: Q2 ?DUP IF 1+ ELSE 9 THEN ;
: Q3 ?DUP IF V +! THEN ;
: Q4 0 SWAP BEGIN ?DUP IF 1- SWAP 3 + SWAP ELSE EXIT THEN AGAIN ;
: Q5 ?DUP IF EXIT ELSE V @ THEN 1+ ;
: L1 CR 0 V ! 5 0 Q1 . . 5 7 Q1 . . . 48 18 G1 . 48 36 G2 . V @ . 5 Q2 . ;
: L2 CR 0 Q2 . 3 V ! 0 Q3 4 Q3 V @ . 6 Q4 . 0 Q5 . 8 Q5 . ;
: DLEN ( -- n ) 10. D 2! 0 BEGIN D 2@ 2DUP D0= 0= WHILE -1. D+ D 2! 1+ REPEAT 2DROP 1+ ;
: L3 CR DLEN . 0. D0= . 1. D0= . 0 1 D0= . -1. D0< . 1. D0< . X @ 0 * S>D D0= . X @ S>D D0< . ;
: L4 CR -5. DABS DROP . V @ 0 * 5 - S>D DABS DROP . V @ 0 * 7 - S>D D>S . V @ 0 * 7 - S>D DABS D>S . 0. DABS . . ;
\ the items under a loop with ?DUP stay as they are, down to the bottom of the stack
: W0 7 V @ 12 BEGIN ?DUP WHILE TUCK MOD REPEAT 8 ;
: A1 V @ 2 = IF 77 V ! ELSE V @ 1+ V ! THEN ;
: C1 DUP 1 AND IF A1 ELSE V @ DROP A1 THEN ;       \ a call, then the end of the word
: L5 CR 1000 V ! W0 DROP SWAP DROP 4 = 1 AND . 5 V ! W0 DROP NIP . 18 V ! W0 DROP NIP . 2 V ! 0 C1 DROP V @ .
    1 V ! 1 C1 DROP V @ . ;
: MAIN L0 L1 L2 L3 L4 L5 ;
