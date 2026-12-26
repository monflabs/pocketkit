\ Loops that keep three items in registers at their start (the 68000: D7 D6 D2), with paths
\ that must match that layout; DO loops, J and >R in words that are not recursive (static
\ cells on the LH5801, I + and J + added from them) and in a recursive one (its frame on the return stack); the frame's
\ base kept across labels (the eZ80's IY).
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ expect text 0 "0 3000 2000"
\ expect text 1 "0 1500 1000"
\ expect text 2 "30 90 30"
\ expect text 3 "120 24 6"
\ expect text 4 "2475 6 45"
\ expect text 5 "154 5"
: STEP3 ( a b n -- a' b' 0 ) BEGIN ROT 2 + ROT 3 + ROT 1- DUP 0= UNTIL ;
: STEP3IF ( a b n -- a' b' 0 )
  BEGIN DUP 1 AND IF ROT 2 + -ROT ELSE SWAP 3 + SWAP THEN 1- DUP 0= UNTIL ;
: STEP3W ( a b c -- a' b' c' ) BEGIN DUP 30 < WHILE ROT 1+ ROT 3 + ROT 1+ REPEAT ;
: NEST ( -- s ) 0 10 0 DO 10 0 DO J + I J * + LOOP LOOP ;
: RSUM ( n -- s ) >R 0 R@ 0 DO I + LOOP R> DROP ;
: CNT ( -- n ) 0 6 1 DO 1+ LOOP ;
: FACT ( n -- n! ) DUP 2 < IF DROP 1 EXIT THEN DUP >R 1- RECURSE R> * ;
: SUMLIM ( lim -- s ) 0 SWAP 0 DO I + LOOP ;
: LIMV ( -- n ) 0 7 0 DO I 7 = IF 100 + THEN I 3 > IF 1+ THEN LOOP 7 * 1+ 7 * ;
: MAIN
  0 0 1000 STEP3 . . . CR
  0 0 1000 STEP3IF . . . CR
  0 0 0 STEP3W . . . CR
  5 FACT . 4 FACT . 3 FACT . CR
  NEST . 4 RSUM . 10 SUMLIM . CR
  LIMV . CNT . ;
