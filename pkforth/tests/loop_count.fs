\ DO loops that never read their index (a back end may count their turns instead), ?DO over
\ cells at the edge of what an address loop allows, and >R values that a back end may keep
\ in registers: nested, across a loop, in a recursive word, with EXIT in a branch.
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ cells 16
\ (0 0 DO is 65536 turns, printed 0; -1 0 ?DO is 65535, printed -1.)
\ expect text 0 "1 256 257 0 5"
\ expect text 1 "0 300 -1 1000 2"
\ expect text 2 "-32768 32767 0 1 -32768"
\ expect text 3 "28 2 24 120 30 5 6"
\ expect text 4 "7 12 0 3 48"
\ machine only: Q1 reads up to 65536 bytes past T, far beyond the data space
CREATE T 4 CELLS ALLOT
VARIABLE V  VARIABLE V2  VARIABLE N
\ constant counts: one byte up to 256 turns, two bytes beyond
: C1 0 V ! 1 0 DO 1 V +! LOOP V @ . ;
: C2 0 V ! 256 0 DO 1 V +! LOOP V @ . ;
: C3 0 V ! 257 0 DO 1 V +! LOOP V @ . ;
: C4 0 V ! 0 0 DO 1 V +! LOOP V @ . ;
: C5 0 V ! -5 -10 DO 1 V +! LOOP V @ . ;
\ counts in a variable, with ?DO; a body that calls a word (the count in the word's cells)
: C6 0 V ! N @ 0 ?DO 1 V +! LOOP V @ . ;
: BUMP 1 V +! ;
: C7 0 V ! 1000 0 DO BUMP LOOP V @ . ;
: C8 0 V ! 5 3 ?DO 1 V +! LOOP 3 3 ?DO 1 V +! LOOP V @ . ;
\ ?DO over cells: 32768 turns run on the address, and still 32768 times
: Q1 ( n -- ) 0 V ! 0 ?DO T I CELLS + @ V2 ! 1 V +! LOOP V @ . ;
: Q2 ( n -- ) 0 V ! 0 ?DO T I + C@ V2 ! 1 V +! LOOP V @ . ;
: Q3 0 V ! 32768 0 ?DO T I CELLS + @ V2 ! 1 V +! LOOP V @ . ;
\ >R
: R1 ( a b -- n ) >R >R R@ R> R> - * ;
: R2 ( a b c -- n ) >R >R >R R> R> R> - - ;
: R3 ( n -- s ) >R 0 5 0 DO R@ + LOOP R> + ;
: R4 ( n -- n! ) DUP 1 > IF DUP >R 1- RECURSE R> * THEN ;
: R5 ( s n -- s ) DUP 0= IF DROP EXIT THEN >R R@ R@ * + R> 1- RECURSE ;
: R6 ( n -- m ) >R R@ 0< IF R> NEGATE EXIT THEN R> ;
\ LEAVE, J in a loop that counts, UNLOOP EXIT, four nested loops
: L1 0 V ! 100 0 DO V @ 1+ DUP V ! 7 = IF LEAVE THEN LOOP V @ . ;
: L2 0 V ! 3 0 DO 4 0 DO J V +! LOOP LOOP V @ . ;
: L3 0 V ! 0 0 ?DO 1 V +! LOOP V @ . ;
: U1 10 0 DO V @ 3 = IF UNLOOP EXIT THEN 1 V +! LOOP ;
\ four nested loops: three of them have registers on some back ends
: N4 0 2 0 DO 2 0 DO 2 0 DO 3 0 DO I J + K + + LOOP LOOP LOOP LOOP . ;
: MAIN C1 C2 C3 C4 C5 CR
  0 N ! C6 300 N ! C6 -1 N ! C6 C7 C8 CR
  32768 Q1 32767 Q1 0 Q1 1 Q2 Q3 CR
  7 3 R1 . 1 2 3 R2 . 4 R3 . 5 R4 . 0 4 R5 . -5 R6 . 6 R6 . CR
  L1 L2 L3 0 V ! U1 V @ . N4 ;
