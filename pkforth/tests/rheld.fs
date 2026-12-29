\ >R values held across the jump back of a loop, whose last use comes before it in the text: the
\ register they are in must not be given to another one (held_to, src/gen/loops.c).
\ expect text 0 "5 0 5 10 5 20 5 30 5"
\ expect text 1 "100 101 102 7"
\ expect text 2 "16 21 9 3"
\ expect text 3 "-3 5 -3"
\ expect text 4 "3 9 6 97"
: W ( n x -- ) >R BEGIN R@ . DUP 3 > IF DROP R> DROP EXIT THEN DUP 10 * >R 1+ R> . AGAIN R> DROP ;
: V ( n x -- ) >R BEGIN DUP 2 > IF DROP R> . EXIT THEN DUP 100 + >R 1+ R> . AGAIN R> DROP ;
VARIABLE T
: U ( a n -- s ) >R T ! 0 R@ 0 DO I + LOOP T @ >R R@ + R> R> XOR + ;
\ values around a routine, in a loop, and as addresses
: M ( n d -- n%d*7 ) >R R@ MOD 7 * R> + ;
: P ( n -- s ) 0 SWAP 0 DO I >R R@ T ! R@ 2* R> - + LOOP ;
: Q ( a -- n ) >R 2 R@ +! 1 R@ @ + R> C@ DROP ;
\ a division by a constant beside a held value, with more items than registers
: D ( -- n n n ) 5 -3 12 BEGIN ?DUP WHILE TUCK MOD REPEAT 42 T C! TUCK DUP >R 64 / R> 64 MOD + ;
\ a value that goes round a loop: the R> at its start is that of the >R before it, then that of the
\ >R at its end, which must be in the same place (held_alone, src/gen/loops.c)
CREATE B 4 ALLOT
: G ( n -- ) B >R BEGIN 1- DUP DUP * 5 + R> DUP 1+ >R C! DUP 0= UNTIL DROP R> B - . ;
: H ( n -- n' ) 100 >R BEGIN R> 1- >R 1- DUP 0= UNTIL DROP R> ;
: MAIN 0 5 W CR 0 7 V CR 3 4 U . 9 7 M . 6 P 6 - . T OFF T Q . CR D . . . CR 3 G B C@ . B 1+ C@ . 3 H . ;
