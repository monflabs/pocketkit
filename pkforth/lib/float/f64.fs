\ f64.fs - --float f64: IEEE 754 double precision (binary64), complete: -0, subnormal
\ numbers, infinities and NaN, every result rounded to the nearest, ties to even. Compiled
\ after the preludes, it redefines every float word of lib/prelude.fs (--float f32's); with
\ --float f64-stack, lib/float/float-stack.fs then puts these numbers on a float stack.
\ This file has the parts; F+ F- F* F/ and (CMP) are in f64-ops.fs, or routines of the
\ processor (src/cpu.h's f64_native), and the other words in f64-words.fs.
\ A float is four cells on the data stack, of 16 bits each whatever the cell width, the
\ highest on top (sign-extended to a cell), as the two cells of an f32: x0 x1 x2 x3. In
\ memory (F! F, FVARIABLE) it is four cells, the highest first, as 2! stores a double.
\ It is Forth, the same on every processor: the numbers are taken apart into limbs of 16
\ bits in cells, whatever the cell width ((L>) (>D) (L+) hide the difference). The loops
\ over limbs are primitives, a routine of each processor (rt/CPU/f64limb.asm): (N+) (N-)
\ (N*S) (N*+) (N*-) (NSHL) (NSHR) (NCMP) (N/S) (CLZ) (src/ir/prims.h).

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

VARIABLE (ST)
: (MSHL) ( a k -- ) 4 (NSHL) DROP ;     \ left by k bits, 0 <= k < 16
: (MSHR1) ( a k -- ) \ right by k bits, 0 <= k < 16; the bits out ORed into (ST)
  4 (NSHR) (ST) @ OR (ST) ! ;
: (MSHR) ( a s -- ) \ right by s bits, s >= 0; the bits out ORed into (ST), cleared first
  0 (ST) !
  DUP 63 > IF DROP DUP (M0=) 0= (ST) ! 4 CELLS ERASE EXIT THEN
  BEGIN DUP 15 > WHILE
    16 - OVER DUP @ (ST) @ OR (ST) !  DUP CELL+ OVER 3 CELLS MOVE  0 SWAP 3 CELLS + !
  REPEAT ?DUP IF (MSHR1) ELSE DROP THEN ;
: (JAM) ( a -- ) \ a sticky bit for what (MSHR) shifted out
  (ST) @ IF DUP @ 1 OR SWAP ! ELSE DROP THEN ;
: (NORM) ( rec -- ) \ M shifted left until its top bit is set (M not 0), E adjusted
  BEGIN DUP 3 CELLS + @ 0= WHILE
    DUP DUP CELL+ 3 CELLS MOVE  0 OVER !  -16 OVER (.E) +!
  REPEAT
  DUP 3 CELLS + @ (CLZ) ?DUP IF 2DUP NEGATE SWAP (.E) +! (MSHL) ELSE DROP THEN ;
: (MINC) ( a -- ) \ M + 1
  4 0 DO DUP I CELLS + DUP @ 1+ $FFFF AND DUP ROT ! IF LEAVE THEN LOOP DROP ;
: (MCMP) ( a b -- n ) 4 (NCMP) ;     \ -1, 0 or 1: the 4 limbs at a against those at b
: (M+) ( -- c ) (X) (Y) 4 (N+) ;        \ X's M + Y's, the carry out
: (M-) ( -- ) (X) (Y) 4 (N-) DROP ;     \ X's M - Y's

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
  4 0 DO (P) I CELLS + (Y) (X) I (L@) 4 (N*+) (P) I 4 + CELLS + ! LOOP
  (X) (.E) @ (Y) (.E) @ + 64 + (X) (.E) !
  (P) 7 CELLS + @ $8000 AND 0= IF (P) 1 8 (NSHL) DROP -1 (X) (.E) +! THEN
  (P) 4 CELLS + (X) 4 CELLS MOVE
  (P) (M0=) 0= IF (X) @ 1 OR (X) ! THEN ;

\ Long division by limbs (Knuth's algorithm D): (BQ) := u / v, 4 limbs, and the remainder in
\ u. v has n = (KN) limbs, n >= 2, the top bit of its top limb set, and u < v * 2^64: u has
\ n + 4 limbs. Each quotient limb is guessed from the top limbs (UM/MOD), at most 2 too
\ large, then corrected.
CREATE (BQ) 4 CELLS ALLOT
VARIABLE (KN)  VARIABLE (KU)  VARIABLE (KV)  VARIABLE (QH)  VARIABLE (RH)  VARIABLE (RB)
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
: (MULSUB) ( j -- flag ) \ u[j..j+n] := u[j..j+n] - qhat * v; 1 if it went below 0
  CELLS (KU) @ + (KV) @ (QH) @ (KN) @ (N*-) ;
: (ADDBACK) ( j -- ) \ u[j..j+n] := u[j..j+n] + v, the carry out of the top dropped
  CELLS (KU) @ + DUP (KV) @ (KN) @ (N+) SWAP (KN) @ CELLS + DUP @ ROT + $FFFF AND SWAP ! ;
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

\ ---- for the comparisons: the bits made a signed 64-bit integer in the order of the floats
: (NAN?) ( rec -- flag ) \ the bits in its limbs are a NaN
  DUP 3 CELLS + @ DUP $7FF0 AND $7FF0 = >R $F AND OVER @ OR OVER CELL+ @ OR SWAP 2 CELLS + @ OR
  0<> R> AND ;
: (KEY) ( rec -- ) \ its limbs (the bits of a float) made the key, offset by 2^63
  DUP 3 CELLS + @ $8000 AND IF
    DUP 3 CELLS + DUP @ $7FFF AND SWAP !
    4 0 DO DUP I CELLS + DUP @ INVERT $FFFF AND SWAP ! LOOP DUP (MINC)
  THEN 3 CELLS + DUP @ $8000 XOR SWAP ! ;
