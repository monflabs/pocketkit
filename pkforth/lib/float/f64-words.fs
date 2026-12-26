\ f64-words.fs - --float f64's other words, after lib/float/f64.fs and F+ F- F* F/ (CMP) (lib/float/
\ f64-ops.fs, or the primitives of the processors that have them).

: FNEGATE ( r1 -- r2 ) -32768 XOR ;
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

\ ---- comparisons, by (CMP): -1, 0 or 1, 2 if one is a NaN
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
: (B*S) ( a u -- ) 0 (BL) @ (N*S) DROP ;  \ a := a * u, u < 2^16
: (B.POW5) ( a k -- ) \ a := a * 5^k
  BEGIN DUP 5 > WHILE OVER 15625 (B*S) 6 - REPEAT
  1 SWAP 0 ?DO 5 * LOOP (B*S) ;
: (B.BITS) ( a -- n ) \ its bits, 0 for 0
  0 (BL) @ 1- DO DUP I (L@) ?DUP IF NIP (CLZ) 16 SWAP - I 16 * + UNLOOP EXIT THEN -1 +LOOP DROP 0 ;
: (B.SHL) ( a s -- ) \ left by s bits
  16 /MOD ?DUP IF ( a k n )
    >R OVER DUP R@ CELLS + (BL) @ R@ - CELLS MOVE OVER R> CELLS ERASE
  THEN (BL) @ (NSHL) DROP ;
: (B.SHR) ( a s -- ) \ right by s bits, truncated
  16 /MOD ?DUP IF ( a k n )
    >R OVER DUP R@ CELLS + SWAP (BL) @ R@ - CELLS MOVE
    OVER (BL) @ R@ - CELLS + R> CELLS ERASE
  THEN (BL) @ (NSHR) DROP ;
: (B.BIT) ( a i -- flag ) 16 /MOD ROT SWAP (L@) SWAP RSHIFT 1 AND 0<> ;
: (B.LOW0?) ( a i -- flag ) \ its bits below bit i are all 0
  16 /MOD >R 1 SWAP LSHIFT 1- OVER R@ (L@) AND IF R> 2DROP FALSE EXIT THEN
  R> 0 ?DO DUP I (L@) IF DROP FALSE UNLOOP EXIT THEN LOOP DROP TRUE ;
: (B.CMP) ( a b -- n ) (BL) @ (NCMP) ;  \ -1, 0 or 1
: (B-) ( a b -- ) (BL) @ (N-) DROP ;      \ a := a - b
: (B.DIV) ( -- ) \ (BQ) := (BA) / (BB), below 2^64; (BA) and (BB) shifted left together,
  \ (BB)'s top bit at the top of a limb, and the remainder (so shifted) in (BA)
  (BB) (B.BITS) DUP 17 < IF 16 + (BA) 16 (B.SHL) (BB) 16 (B.SHL) THEN
  DUP NEGATE 15 AND DUP IF (BA) OVER (B.SHL) (BB) OVER (B.SHL) THEN + 16 / (KN) !
  (BA) (KU) ! (BB) (KV) ! (KD) ;
: (B.RND) ( a s -- ) \ (BQ) := a / 2^s (s > 0) rounded to the nearest, ties to even
  2DUP 1- (B.BIT) >R  2DUP 1- (B.LOW0?) 0= >R
  OVER SWAP (B.SHR) (BQ) 4 CELLS MOVE
  R> R> IF (BQ) @ 1 AND OR IF (BQ) (MINC) THEN ELSE DROP THEN ;
: (M/S) ( a u -- r ) 4 (N/S) ;  \ the 4 limbs at a divided by u < 2^16; the remainder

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
    >R (BA) 10 R> (BL) @ (N*S) DROP (BA) (M0=) 0= IF 1 >F.ND +! THEN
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
