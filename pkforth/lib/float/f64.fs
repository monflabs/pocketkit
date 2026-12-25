\ f64.fs - --float f64: IEEE 754 double precision (binary64), complete: -0, subnormal
\ numbers, infinities and NaN, every result rounded to the nearest, ties to even. Compiled
\ after the preludes, it redefines every float word of lib/prelude.fs (--float f32's); with
\ --float f64-stack, lib/float/float-stack.fs then puts these numbers on a float stack.
\ A float is four cells on the data stack, of 16 bits each whatever the cell width, the
\ highest on top (sign-extended to a cell), as the two cells of an f32: x0 x1 x2 x3. In
\ memory (F! F, FVARIABLE) it is four cells, the highest first, as 2! stores a double.
\ Everything is Forth, the same on every processor: the numbers are taken apart into limbs
\ of 16 bits in cells, whatever the cell width ((L+) (L-) (L*+) hide the difference).

1 CELLS 8 * CONSTANT (CB)               \ the cell's bits: 16, 24 or 32
(CB) 16 = CONSTANT (C16)

\ ---- limbs: numbers of 16 bits in cells
: (SX) ( x -- x' ) \ 16 bits sign-extended to a cell
  (C16) 0= IF $8000 XOR $8000 - THEN ;
: (L>) ( ud -- lo hi ) \ ud below 2^32: its low and high 16 bits
  (C16) IF EXIT THEN >R DUP $FFFF AND SWAP 16 RSHIFT R> (CB) 16 - LSHIFT OR ;
: (>D) ( lo hi -- ud ) \ two limbs as a double
  (C16) IF EXIT THEN DUP 16 LSHIFT ROT OR SWAP (CB) 16 - RSHIFT
  (CB) 24 = IF SWAP $FFFFFF AND SWAP THEN ;
: (L+) ( a b c -- s c' ) \ a + b + c (c 0 or 1): 16 bits and the carry
  (C16) IF >R 0 SWAP 0 D+ R> 0 D+ EXIT THEN + + DUP $FFFF AND SWAP 16 RSHIFT ;
: (L-) ( a b c -- d c' ) \ a - b - c: 16 bits and 1 if it borrowed
  (C16) IF >R 0 SWAP 0 D- R> 0 D- NEGATE EXIT THEN + - DUP $FFFF AND SWAP 0< NEGATE ;
: (L*+) ( a b c d -- lo hi ) \ a * b + c + d, below 2^32
  >R >R UM* R> 0 D+ R> 0 D+ (L>) ;

\ ---- numbers taken apart (records): 4 limbs M, the lowest first, then E, the sign (0 or
\ $8000) and the kind (0 zero, 1 finite, 2 infinite, 3 NaN). A finite one is M * 2^E with
\ the top bit of M set.
: (REC) ( "name" -- ) CREATE 7 CELLS ALLOT ;
(REC) (X)  (REC) (Y)  (REC) (T)
: (.E) ( rec -- a ) 4 CELLS + ;
: (.S) ( rec -- a ) 5 CELLS + ;
: (.K) ( rec -- a ) 6 CELLS + ;
: (L@) ( a i -- x ) CELLS + @ ;
: (XY) ( -- ) \ exchange X and Y
  (X) (T) 7 CELLS MOVE  (Y) (X) 7 CELLS MOVE  (T) (Y) 7 CELLS MOVE ;
: (Y>X) ( -- ) (Y) (X) 7 CELLS MOVE ;
: (F>R) ( r a -- ) \ the four cells of r, as limbs
  >R $FFFF AND R@ 3 CELLS + !  R@ 2 CELLS + !  R@ CELL+ !  R> ! ;
: (R>F) ( a -- r ) >R R@ @ R@ CELL+ @ R@ 2 CELLS + @ R> 3 CELLS + @ (SX) ;
: (M0=) ( a -- flag ) >R R@ @ R@ CELL+ @ OR R@ 2 CELLS + @ OR R> 3 CELLS + @ OR 0= ;

VARIABLE (K)  VARIABLE (C)  VARIABLE (ST)
: (NSHL) ( a k n -- ) \ the n limbs at a shifted left by k bits, 0 < k < 16; (C) the bits out
  SWAP (K) ! 0 (C) ! 0 DO
    DUP I CELLS + DUP @ DUP (K) @ LSHIFT (C) @ OR $FFFF AND ROT ! 16 (K) @ - RSHIFT (C) !
  LOOP DROP ;
: (MSHL) ( a k -- ) 4 (NSHL) ;
: (MSHR1) ( a k -- ) \ right by k bits, 0 < k < 16; the bits out ORed into (ST)
  (K) ! 0 (C) ! 0 3 DO
    DUP I CELLS + DUP @ DUP (K) @ RSHIFT (C) @ OR ROT ! 16 (K) @ - LSHIFT $FFFF AND (C) !
  -1 +LOOP DROP (C) @ (ST) @ OR (ST) ! ;
: (MSHR) ( a s -- ) \ right by s bits, s >= 0; the bits out ORed into (ST), cleared first
  0 (ST) !
  DUP 63 > IF DROP DUP (M0=) 0= (ST) ! 4 CELLS ERASE EXIT THEN
  BEGIN DUP 15 > WHILE
    16 - OVER DUP @ (ST) @ OR (ST) !  DUP CELL+ OVER 3 CELLS MOVE  0 SWAP 3 CELLS + !
  REPEAT ?DUP IF (MSHR1) ELSE DROP THEN ;
: (JAM) ( a -- ) \ a sticky bit for what (MSHR) shifted out
  (ST) @ IF DUP @ 1 OR SWAP ! ELSE DROP THEN ;
: (CLZ) ( x -- n ) \ the zeros above the top bit of a limb that is not 0
  0 SWAP BEGIN DUP $8000 AND 0= WHILE 2* SWAP 1+ SWAP REPEAT DROP ;
: (NORM) ( rec -- ) \ M shifted left until its top bit is set (M not 0), E adjusted
  BEGIN DUP 3 CELLS + @ 0= WHILE
    DUP DUP CELL+ 3 CELLS MOVE  0 OVER !  -16 OVER (.E) +!
  REPEAT
  DUP 3 CELLS + @ (CLZ) ?DUP IF 2DUP NEGATE SWAP (.E) +! (MSHL) ELSE DROP THEN ;
: (MINC) ( a -- ) \ M + 1
  4 0 DO DUP I CELLS + DUP @ 1+ $FFFF AND DUP ROT ! IF LEAVE THEN LOOP DROP ;
: (MCMP) ( a b -- n ) \ -1, 0 or 1: the 4 limbs at a against those at b
  0 3 DO
    OVER I (L@) OVER I (L@) 2DUP <> IF U< IF -1 ELSE 1 THEN NIP NIP UNLOOP EXIT THEN 2DROP
  -1 +LOOP 2DROP 0 ;
: (M+) ( -- c ) \ X's M + Y's, the carry out
  0 (C) ! 4 0 DO (X) I CELLS + DUP @ (Y) I (L@) (C) @ (L+) (C) ! SWAP ! LOOP (C) @ ;
: (M-) ( -- ) \ X's M - Y's
  0 (C) ! 4 0 DO (X) I CELLS + DUP @ (Y) I (L@) (C) @ (L-) (C) ! SWAP ! LOOP ;

\ ---- unpacking and packing
: (UNPACK) ( r rec -- )
  DUP >R (F>R)
  R@ 3 CELLS + @ DUP $8000 AND R@ (.S) !
  DUP 4 RSHIFT $7FF AND SWAP $F AND R@ 3 CELLS + ! ( ex )
  DUP 2047 = IF DROP R@ (M0=) IF 2 ELSE 3 THEN R> (.K) ! EXIT THEN
  ?DUP IF $10 R@ 3 CELLS + +! ELSE R@ (M0=) IF 0 R> (.K) ! EXIT THEN 1 THEN
  1086 - R@ (.E) !  1 R@ (.K) !  R@ 11 (MSHL) R> (NORM) ;
: (SPECIAL) ( sign kind -- r ) \ zero (0), an infinity (2) or a NaN (3)
  DUP 3 = IF 2DROP $7FF8 ELSE 2 = IF $7FF0 OR THEN THEN >R 0 0 0 R> (SX) ;
: (PACK) ( rec -- r ) \ rounded to the nearest, ties to even
  >R R@ (.S) @ R@ (.K) @ DUP 1 <> IF (SPECIAL) R> DROP EXIT THEN DROP
  R@ (.E) @ 1086 + ( sign b )
  DUP 2046 > IF DROP 2 (SPECIAL) R> DROP EXIT THEN
  DUP 1 < IF R@ 1 ROT - (MSHR) R@ (JAM) 1 THEN
  R@ @ $7FF AND  0 (ST) ! R@ 11 (MSHR1) ( sign b rest )
  SWAP 1- 4 LSHIFT R@ 3 CELLS + +!
  DUP $400 AND IF $3FF AND R@ @ 1 AND OR IF R@ (MINC) THEN ELSE DROP THEN
  R@ 3 CELLS + DUP @ ROT OR SWAP ! R> (R>F) ;

\ ---- the arithmetic, on X and Y: the result in X
: (KIND) ( rec -- k ) (.K) @ ;
: (ADD) ( -- )
  (X) (KIND) 3 = (Y) (KIND) 3 = OR IF 3 (X) (.K) ! EXIT THEN
  (X) (KIND) 2 = IF
    (Y) (KIND) 2 = (X) (.S) @ (Y) (.S) @ <> AND IF 3 (X) (.K) ! THEN EXIT THEN
  (Y) (KIND) 2 = IF (Y>X) EXIT THEN
  (Y) (KIND) 0= IF (X) (KIND) 0= IF (Y) (.S) @ (X) (.S) @ AND (X) (.S) ! THEN EXIT THEN
  (X) (KIND) 0= IF (Y>X) EXIT THEN
  (X) (.E) @ (Y) (.E) @ < IF (XY) THEN
  (Y) (X) (.E) @ (Y) (.E) @ - (MSHR) (Y) (JAM)  (X) (.E) @ (Y) (.E) !
  (X) (.S) @ (Y) (.S) @ = IF
    (M+) IF (X) 1 (MSHR) (X) (JAM) (X) 3 CELLS + DUP @ $8000 OR SWAP ! 1 (X) (.E) +! THEN EXIT
  THEN
  (X) (Y) (MCMP) DUP 0= IF DROP 0 (X) (.K) ! 0 (X) (.S) ! EXIT THEN
  0< IF (XY) THEN (M-) (X) (NORM) ;

CREATE (P) 8 CELLS ALLOT
: (MUL) ( -- )
  (X) (.S) @ (Y) (.S) @ XOR (X) (.S) !
  (X) (KIND) 3 = (Y) (KIND) 3 = OR IF 3 (X) (.K) ! EXIT THEN
  (X) (KIND) 2 = (Y) (KIND) 2 = OR IF
    (X) (KIND) (Y) (KIND) * IF 2 ELSE 3 THEN (X) (.K) ! EXIT THEN
  (X) (KIND) 0= (Y) (KIND) 0= OR IF 0 (X) (.K) ! EXIT THEN
  (P) 8 CELLS ERASE
  4 0 DO
    0 (C) !
    4 0 DO
      (X) J (L@) (Y) I (L@) (P) I J + CELLS + DUP >R @ (C) @ (L*+) (C) ! R> !
    LOOP
    (C) @ (P) I 4 + CELLS + !
  LOOP
  (X) (.E) @ (Y) (.E) @ + 64 + (X) (.E) !
  (P) 7 CELLS + @ $8000 AND 0= IF (P) 1 8 (NSHL) -1 (X) (.E) +! THEN
  (P) 4 CELLS + (X) 4 CELLS MOVE
  (P) (M0=) 0= IF (X) @ 1 OR (X) ! THEN ;

\ Long division by limbs (Knuth's algorithm D): (BQ) := u / v, 4 limbs, and the remainder in
\ u. v has n = (KN) limbs, n >= 2, the top bit of its top limb set, and u < v * 2^64: u has
\ n + 4 limbs. Each quotient limb is guessed from the top limbs (UM/MOD), at most 2 too
\ large, then corrected.
CREATE (BQ) 4 CELLS ALLOT
VARIABLE (KN)  VARIABLE (KU)  VARIABLE (KV)  VARIABLE (QH)  VARIABLE (RH)  VARIABLE (RB)
VARIABLE (BW)
: (U@) ( i -- x ) CELLS (KU) @ + @ ;
: (V@) ( i -- x ) CELLS (KV) @ + @ ;
: (QHAT) ( j -- ) \ (QH): the guess for quotient limb j
  (KN) @ + DUP >R (U@) R@ 1- (U@) ( uh um )
  OVER (KN) @ 1- (V@) U< IF
    SWAP (>D) (KN) @ 1- (V@) UM/MOD (QH) ! (RH) ! FALSE (RB) !
  ELSE \ uh = v[n-1]: b - 1, and the remainder may be b or more
    NIP $FFFF (QH) ! (KN) @ 1- (V@) 0 (L+) (RB) ! (RH) !
  THEN
  BEGIN
    (RB) @ IF FALSE ELSE
      R@ 2 - (U@) (RH) @ (>D) (QH) @ (KN) @ 2 - (V@) UM* DU< THEN
  WHILE \ qhat * v[n-2] > rhat * b + u[j+n-2]: one less
    -1 (QH) +! (RH) @ (KN) @ 1- (V@) 0 (L+) (RB) ! (RH) !
  REPEAT R> DROP ;
: (MULSUB) ( j -- flag ) \ u[j..j+n] := u[j..j+n] - qhat * v; true if it went below 0
  0 (C) ! 0 (BW) !
  (KN) @ 0 DO
    (QH) @ I (V@) (C) @ 0 (L*+) (C) !
    OVER I + CELLS (KU) @ + DUP >R @ SWAP (BW) @ (L-) (BW) ! R> !
  LOOP
  (KN) @ + CELLS (KU) @ + DUP @ (C) @ (BW) @ (L-) >R SWAP ! R> ;
: (ADDBACK) ( j -- ) \ u[j..j+n] := u[j..j+n] + v, the carry out of the top dropped
  0 (C) ! (KN) @ 0 DO DUP I + CELLS (KU) @ + DUP @ I (V@) (C) @ (L+) (C) ! SWAP ! LOOP
  (KN) @ + CELLS (KU) @ + DUP @ (C) @ + $FFFF AND SWAP ! ;
: (KD) ( -- )
  0 3 DO
    I (QHAT) I (MULSUB) IF -1 (QH) +! I (ADDBACK) THEN (QH) @ (BQ) I CELLS + !
  -1 +LOOP ;

CREATE (U8) 8 CELLS ALLOT
: (DIV) ( -- )
  (X) (.S) @ (Y) (.S) @ XOR (X) (.S) !
  (X) (KIND) 3 = (Y) (KIND) 3 = OR IF 3 (X) (.K) ! EXIT THEN
  (X) (KIND) 2 = IF (Y) (KIND) 2 = IF 3 (X) (.K) ! THEN EXIT THEN
  (Y) (KIND) 2 = IF 0 (X) (.K) ! EXIT THEN
  (Y) (KIND) 0= IF (X) (KIND) IF 2 ELSE 3 THEN (X) (.K) ! EXIT THEN
  (X) (KIND) 0= IF EXIT THEN
  \ X * 2^64 / Y, with X < Y (halved if not: its low bits are 0): a quotient of 64 bits
  (X) (Y) (MCMP) 0< 0= IF (X) 1 (MSHR) 1 (X) (.E) +! THEN
  (X) (.E) @ (Y) (.E) @ - 64 - (X) (.E) !
  (U8) 4 CELLS ERASE  (X) (U8) 4 CELLS + 4 CELLS MOVE
  (U8) (KU) ! (Y) (KV) ! 4 (KN) ! (KD)
  (U8) (M0=) 0= (BQ) (X) 4 CELLS MOVE IF (X) @ 1 OR (X) ! THEN ;

: F+ ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (ADD) (X) (PACK) ;
: FNEGATE ( r1 -- r2 ) -32768 XOR ;
: F- ( r1 r2 -- r3 ) FNEGATE F+ ;
: F* ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (MUL) (X) (PACK) ;
: F/ ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (DIV) (X) (PACK) ;
: FABS ( r1 -- r2 ) $7FFF AND ;

\ ---- the stack, memory
: FDUP ( r -- r r ) 2OVER 2OVER ;
: FDROP ( r -- ) 2DROP 2DROP ;
: FSWAP ( r1 r2 -- r2 r1 ) 2ROT 2>R 2ROT 2R> ;
: FOVER ( r1 r2 -- r1 r2 r1 ) 7 PICK 7 PICK 7 PICK 7 PICK ;
: F@ ( a-addr -- r ) DUP [ 2 CELLS ] LITERAL + 2@ ROT 2@ ;
: F! ( r a-addr -- ) DUP >R 2! R> [ 2 CELLS ] LITERAL + 2! ;
CREATE (FT) 4 CELLS ALLOT
: FROT ( r1 r2 r3 -- r2 r3 r1 ) (FT) F! FSWAP (FT) F@ FSWAP ;
: FNIP ( r1 r2 -- r2 ) FSWAP FDROP ;
: FTUCK ( r1 r2 -- r2 r1 r2 ) FSWAP FOVER ;
: FDEPTH ( -- +n ) DEPTH 2/ 2/ ;
: FLOATS ( n1 -- n2 ) 2* 2* CELLS ;
: FLOAT+ ( a-addr1 -- a-addr2 ) [ 4 CELLS ] LITERAL + ;

\ ---- comparisons: the bits made a signed 64-bit integer in the order of the floats
: (NAN?) ( rec -- flag ) \ the bits in its limbs are a NaN
  DUP 3 CELLS + @ DUP $7FF0 AND $7FF0 = >R $F AND OVER @ OR OVER CELL+ @ OR SWAP 2 CELLS + @ OR
  0<> R> AND ;
: (KEY) ( rec -- ) \ its limbs (the bits of a float) made the key, offset by 2^63
  DUP 3 CELLS + @ $8000 AND IF
    DUP 3 CELLS + DUP @ $7FFF AND SWAP !
    4 0 DO DUP I CELLS + DUP @ INVERT $FFFF AND SWAP ! LOOP DUP (MINC)
  THEN 3 CELLS + DUP @ $8000 XOR SWAP ! ;
: (CMP) ( r1 r2 -- n ) \ -1, 0 or 1, 2 if one is a NaN
  (Y) (F>R) (X) (F>R)
  (X) (NAN?) (Y) (NAN?) OR IF 2 EXIT THEN
  (X) (KEY) (Y) (KEY) (X) (Y) (MCMP) ;
: F= ( r1 r2 -- flag ) (CMP) 0= ;
: F<> ( r1 r2 -- flag ) F= 0= ;
: F< ( r1 r2 -- flag ) (CMP) -1 = ;
: F> ( r1 r2 -- flag ) (CMP) 1 = ;
: F<= ( r1 r2 -- flag ) (CMP) 1 < ;
: F>= ( r1 r2 -- flag ) (CMP) DUP 0= SWAP 1 = OR ;
: F0= ( r -- flag ) $7FFF AND OR OR OR 0= ;
: F0< ( r -- flag ) 0 0 0 0 F< ;
: FMAX ( r1 r2 -- r3 ) FOVER FOVER F< IF FSWAP THEN FDROP ;
: FMIN ( r1 r2 -- r3 ) FOVER FOVER F< INVERT IF FSWAP THEN FDROP ;

\ ---- conversions
(CB) 2* 1- 16 / CONSTANT (DT)            \ the limb of a double's sign bit: 1, 2 or 3
: (D>M) ( ud -- ) \ into X's M
  (X) 4 CELLS ERASE
  (C16) IF (X) CELL+ ! (X) ! EXIT THEN
  (CB) 24 = IF
    DUP 8 RSHIFT (X) 2 CELLS + !  8 LSHIFT $FFFF AND OVER 16 RSHIFT OR (X) CELL+ !
    $FFFF AND (X) ! EXIT THEN
  DUP 16 RSHIFT (X) 3 CELLS + !  $FFFF AND (X) 2 CELLS + !
  DUP 16 RSHIFT (X) CELL+ !  $FFFF AND (X) ! ;
: (M>D) ( -- ud ) \ X's M as a double (what fits)
  (X) @ (X) CELL+ @
  (C16) IF EXIT THEN
  (CB) 24 = IF DUP 16 LSHIFT ROT OR $FFFFFF AND SWAP 8 RSHIFT (X) 2 CELLS + @ 8 LSHIFT OR EXIT THEN
  16 LSHIFT OR (X) 2 CELLS + @ (X) 3 CELLS + @ 16 LSHIFT OR ;
: (FITS?) ( neg -- flag ) \ X's M fits in a double, negated if neg
  4 (DT) 1+ ?DO (X) I (L@) IF DROP FALSE UNLOOP EXIT THEN LOOP
  (X) (DT) (L@) DUP $8000 U< IF 2DROP TRUE EXIT THEN
  $8000 = AND 0= IF FALSE EXIT THEN
  TRUE (DT) 0 ?DO (X) I (L@) IF DROP FALSE THEN LOOP ;
: D>F ( d -- r )
  DUP 0< $8000 AND (X) (.S) !  DABS (D>M)
  (X) (M0=) IF 0 (X) (.K) ! ELSE 1 (X) (.K) ! 0 (X) (.E) ! (X) (NORM) THEN (X) (PACK) ;
: F>D ( r -- d ) \ toward zero; -11 if it does not fit
  (X) (UNPACK) (X) (KIND) DUP 1 > IF -11 THROW THEN 0= IF 0. EXIT THEN
  (X) (.E) @ DUP 0> IF -11 THROW THEN NEGATE (X) SWAP (MSHR)
  (X) (.S) @ DUP (FITS?) 0= IF -11 THROW THEN (M>D) ROT IF DNEGATE THEN ;
: S>F ( n -- r ) S>D D>F ;
: F>S ( r -- n ) F>D D>S ;

\ ---- rounding to integers
: FTRUNC ( r1 -- r2 ) \ toward zero
  DUP 4 RSHIFT $7FF AND DUP 1075 < 0= IF
    2047 = IF FDUP (X) (F>R) (X) (NAN?) IF FDROP 0 3 (SPECIAL) THEN THEN EXIT THEN
  DUP 1023 < IF DROP $8000 AND >R 2DROP DROP 0 0 0 R> (SX) EXIT THEN
  1075 SWAP - >R (X) (F>R) (X) R> ( a n ) \ the n low bits cleared
  BEGIN DUP 15 > WHILE OVER 0 SWAP ! SWAP CELL+ SWAP 16 - REPEAT
  ?DUP IF 1 SWAP LSHIFT NEGATE OVER @ AND SWAP ! ELSE DROP THEN (X) (R>F) ;
: FLOOR ( r1 -- r2 ) FDUP FTRUNC FSWAP FOVER F< IF -1E F+ THEN ;
: FROUND ( r1 -- r2 ) \ to the nearest, ties to even
  FDUP FTRUNC FTUCK F- FDUP FABS 0.5E F-
  FDUP F0< IF FDROP FDROP EXIT THEN
  F0= IF FOVER 0.5E F* FDUP FTRUNC F= IF FDROP EXIT THEN THEN
  F0< IF -1E ELSE 1E THEN F+ ;

\ ---- big integers for the decimal conversions: (BN#) limbs of 16 bits in cells, the lowest
\ first; each operation works on the first (BL) of them
72 CONSTANT (BN#)
CREATE (BA) (BN#) CELLS ALLOT  CREATE (BB) (BN#) CELLS ALLOT
VARIABLE (BL)
: (B0) ( a -- ) (BN#) CELLS ERASE ;
: (B.LEN) ( bits -- ) 16 / 6 + (BN#) MIN (BL) ! ;     \ (BL) for numbers of up to bits
: (B*S) ( a u -- ) \ a := a * u, u < 2^16
  (K) ! 0 (C) ! (BL) @ 0 DO DUP I CELLS + DUP @ (K) @ (C) @ 0 (L*+) (C) ! SWAP ! LOOP DROP ;
: (B+S) ( a u -- ) \ a := a + u, u < 2^16
  (BL) @ 0 DO OVER I CELLS + DUP @ ROT 0 (L+) >R SWAP ! R> LOOP 2DROP ;
: (B.POW5) ( a k -- ) \ a := a * 5^k
  BEGIN DUP 5 > WHILE OVER 15625 (B*S) 6 - REPEAT
  1 SWAP 0 ?DO 5 * LOOP (B*S) ;
: (B.BITS) ( a -- n ) \ its bits, 0 for 0
  0 (BL) @ 1- DO DUP I (L@) ?DUP IF NIP (CLZ) 16 SWAP - I 16 * + UNLOOP EXIT THEN -1 +LOOP DROP 0 ;
: (B.SHL) ( a s -- ) \ left by s bits
  16 /MOD ?DUP IF ( a k n )
    >R OVER DUP R@ CELLS + (BL) @ R@ - CELLS MOVE OVER R> CELLS ERASE
  THEN ?DUP IF (K) ! 0 (C) ! (BL) @ 0 DO
    DUP I CELLS + DUP @ DUP (K) @ LSHIFT (C) @ OR $FFFF AND ROT ! 16 (K) @ - RSHIFT (C) !
  LOOP THEN DROP ;
: (B.SHR) ( a s -- ) \ right by s bits, truncated
  16 /MOD ?DUP IF ( a k n )
    >R OVER DUP R@ CELLS + SWAP (BL) @ R@ - CELLS MOVE
    OVER (BL) @ R@ - CELLS + R> CELLS ERASE
  THEN ?DUP IF (K) ! 0 (C) ! 0 (BL) @ 1- DO
    DUP I CELLS + DUP @ DUP (K) @ RSHIFT (C) @ OR ROT ! 16 (K) @ - LSHIFT $FFFF AND (C) !
  -1 +LOOP THEN DROP ;
: (B.BIT) ( a i -- flag ) 16 /MOD ROT SWAP (L@) SWAP RSHIFT 1 AND 0<> ;
: (B.LOW0?) ( a i -- flag ) \ its bits below bit i are all 0
  16 /MOD >R 1 SWAP LSHIFT 1- OVER R@ (L@) AND IF R> 2DROP FALSE EXIT THEN
  R> 0 ?DO DUP I (L@) IF DROP FALSE UNLOOP EXIT THEN LOOP DROP TRUE ;
: (B.CMP) ( a b -- n ) \ -1, 0 or 1
  0 (BL) @ 1- DO
    OVER I (L@) OVER I (L@) 2DUP <> IF U< IF -1 ELSE 1 THEN NIP NIP UNLOOP EXIT THEN 2DROP
  -1 +LOOP 2DROP 0 ;
: (B-) ( a b -- ) \ a := a - b
  0 (C) ! (BL) @ 0 DO OVER I CELLS + DUP @ 2 PICK I (L@) (C) @ (L-) (C) ! SWAP ! LOOP 2DROP ;
: (B.DIV) ( -- ) \ (BQ) := (BA) / (BB), below 2^64; (BA) and (BB) shifted left together,
  \ (BB)'s top bit at the top of a limb, and the remainder (so shifted) in (BA)
  (BB) (B.BITS) DUP 17 < IF 16 + (BA) 16 (B.SHL) (BB) 16 (B.SHL) THEN
  DUP NEGATE 15 AND DUP IF (BA) OVER (B.SHL) (BB) OVER (B.SHL) THEN + 16 / (KN) !
  (BA) (KU) ! (BB) (KV) ! (KD) ;
: (B.RND) ( a s -- ) \ (BQ) := a / 2^s (s > 0) rounded to the nearest, ties to even
  2DUP 1- (B.BIT) >R  2DUP 1- (B.LOW0?) 0= >R
  OVER SWAP (B.SHR) (BQ) 4 CELLS MOVE
  R> R> IF (BQ) @ 1 AND OR IF (BQ) (MINC) THEN ELSE DROP THEN ;
: (M/S) ( a u -- r ) \ the 4 limbs at a divided by u < 2^16; the remainder
  (K) ! 0 0 3 DO OVER I CELLS + DUP >R @ SWAP (>D) (K) @ UM/MOD R> ! -1 +LOOP NIP ;

\ ---- >FLOAT: an optional sign, decimal digits with at most one point (at least one digit),
\ then optionally an exponent: E, e, D or d, an optional sign and digits (maybe none). The
\ first 19 significant digits make an integer N (the others count as 0s), and the result is
\ the float nearest N * 10^exponent, ties to even; false if that is infinite. As src/fmath.c's
\ fmath_atod(), which reads the literals. The prelude's >F.SIGN >F.ECHAR and their variables.
: (>F.CHAR) ( char -- flag ) \ a character of the significand: true if it is one
  DUP '.' = IF DROP >F.PT @ IF FALSE ELSE TRUE >F.PT ! TRUE THEN EXIT THEN
  >F.DIGIT 0= IF DROP FALSE EXIT THEN
  TRUE >F.DG !
  >F.ND @ 19 < IF
    (BA) 10 (B*S) (BA) SWAP (B+S) (BA) (M0=) 0= IF 1 >F.ND +! THEN
    >F.PT @ IF -1 >F.SC +! THEN
  ELSE DROP >F.PT @ 0= IF 1 >F.SC +! THEN THEN TRUE ;
: (>F.MAKE) ( e10 -- ) \ X := N * 10^e10 (N in (BA), not 0), before rounding: M with a
  \ sticky bit, E
  1 (X) (.K) !
  DUP 0< 0= IF \ N * 5^e10, its top 64 bits, * 2^e10
    DUP 149 64 */ 80 + (B.LEN)  (BA) OVER (B.POW5)
    (BA) (B.BITS) 64 - 0 MAX ( e10 sh )
    DUP IF (BA) OVER (B.LOW0?) 0= >R (BA) OVER (B.SHR) R> ELSE FALSE THEN
    >R + (X) (.E) !  (BA) (X) 4 CELLS MOVE  R> IF (X) @ 1 OR (X) ! THEN (X) (NORM) EXIT
  THEN \ N * 2^k / 5^-e10, a quotient of 63 or 64 bits, * 2^(e10-k)
  NEGATE DUP 149 64 */ 80 + (B.LEN)
  (BB) (B0) 1 (BB) ! (BB) OVER (B.POW5)
  63 (BB) (B.BITS) + (BA) (B.BITS) - ( m k )
  (BA) OVER (B.SHL)  + NEGATE (X) (.E) !
  (B.DIV) (BQ) (X) 4 CELLS MOVE
  (BA) (B.BITS) IF (X) @ 1 OR (X) ! THEN (X) (NORM) ;
: >FLOAT ( c-addr u -- r true | false )
  (BA) (B0) 4 (BL) !
  0 >F.ND !  0 >F.SC !  FALSE >F.PT !  FALSE >F.DG !  0 >F.EX !
  >F.SIGN >R
  BEGIN DUP IF OVER C@ (>F.CHAR) ELSE FALSE THEN WHILE 1 /STRING REPEAT
  DUP IF OVER C@ 32 OR DUP 'e' = SWAP 'd' = OR IF
    1 /STRING >F.SIGN >R
    BEGIN DUP IF OVER C@ >F.ECHAR ELSE FALSE THEN WHILE 1 /STRING REPEAT
    R> IF >F.EX @ NEGATE >F.EX ! THEN
  THEN THEN
  NIP >F.DG @ 0= OR IF R> DROP FALSE EXIT THEN
  R> $8000 AND (X) (.S) !
  (BA) (M0=) IF 0 (X) (.K) ! ELSE
    >F.SC @ >F.EX @ + DUP 309 > IF DROP FALSE EXIT THEN
    DUP -343 < IF DROP 0 (X) (.K) ! ELSE (>F.MAKE) THEN
  THEN
  (X) (PACK) DUP $7FF0 AND $7FF0 = IF FDROP FALSE EXIT THEN TRUE ;

\ ---- REPRESENT: the decimal digits of |r| rounded to the nearest, ties to even: up to 17
\ significant digits, then 0s to fill u. An infinity or a NaN writes inf or nan (then
\ spaces), n = 0 and flag2 false. u = 0 is 256, as in Forth850.
: (RP.N) ( k -- ) \ (BQ) := |X| * 10^k rounded to the nearest, ties to even
  (BA) (B0)
  DUP 0< 0= IF \ M * 5^k, * 2^(E+k)
    DUP 149 64 */ 80 + (B.LEN)  (X) (BA) 4 CELLS MOVE  (BA) OVER (B.POW5)
    (X) (.E) @ + DUP 0< IF NEGATE (BA) SWAP (B.RND) EXIT THEN
    (BA) SWAP (B.SHL) (BA) (BQ) 4 CELLS MOVE EXIT
  THEN \ M * 2^(E+k) / 5^-k
  NEGATE DUP 149 64 */ 80 + (B.LEN)
  (BB) (B0) 1 (BB) ! (BB) OVER (B.POW5)  (X) (BA) 4 CELLS MOVE
  (X) (.E) @ SWAP - DUP 0< IF NEGATE (BB) SWAP (B.SHL) ELSE (BA) SWAP (B.SHL) THEN
  (B.DIV)  (BA) 1 (B.SHL) (BA) (BB) (B.CMP) DUP 0> SWAP 0= (BQ) @ 1 AND AND OR
  IF (BQ) (MINC) THEN ;
VARIABLE (RA)  VARIABLE (RU)  VARIABLE (RD)  VARIABLE (RE)
CREATE (DG) 20 ALLOT
: (DIGITS) ( -- n ) \ (BQ) in decimal, the last digit at (DG)+19: how many (0 for 0)
  (BQ) (M0=) IF 0 EXIT THEN
  0 BEGIN (BQ) 10 (M/S) '0' + OVER 19 SWAP - (DG) + C! 1+ (BQ) (M0=) UNTIL ;
: (RP.TRY) ( -- flag ) \ the digits, if (RE) is the decimal exponent; otherwise false, (RE) moved
  (RD) @ 1- (RE) @ - (RP.N) (DIGITS) (RD) @ - ?DUP IF 0< IF -1 ELSE 1 THEN (RE) +! FALSE EXIT THEN
  TRUE ;
: REPRESENT ( r c-addr u -- n flag1 flag2 )
  1- 255 AND 1+ (RU) ! (RA) !
  (X) (UNPACK) (X) (.S) @ 0<> >R
  (X) (KIND) 1 > IF
    (RA) @ (RU) @ BLANK
    (X) (KIND) 3 = IF S" nan" ELSE S" inf" THEN (RU) @ MIN (RA) @ SWAP MOVE
    0 R> FALSE EXIT THEN
  (RA) @ (RU) @ '0' FILL
  (X) (KIND) 0= IF 1 R> TRUE EXIT THEN
  (RU) @ 17 MIN (RD) !
  (X) (.E) @ 63 + 1233 M* 4096 FM/MOD NIP (RE) !      \ about log10 |r|, maybe 1 less
  BEGIN (RP.TRY) UNTIL
  (DG) 20 + (RD) @ - (RA) @ (RD) @ MOVE
  (RE) @ 1+ R> TRUE ;

16 TO PRECISION
: F. ( r -- ) F.DIGITS F.PRECISION REPRESENT F.OUT ;
: F.NAN? ( r -- flag ) (X) (F>R) (X) (NAN?) ;
: F.FINITE? ( r -- flag ) NIP NIP NIP $7FF0 AND $7FF0 <> ;
