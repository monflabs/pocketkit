\ bcd.fs - --float bcd: BASIC's 10-digit decimal numbers (8 bytes, BCD), computed by the ROM,
\ on the float stack (--target g850 only). F+ F- F* F/ FNEGATE FABS FLOOR, the comparisons,
\ the functions (FSQRT FSIN ...), S>F, FDUP FDROP FSWAP FOVER FDEPTH F@ F! are BASIC's
\ routines under the F names (bcd_alias, src/front/compile.c); the other float words are
\ here, redefined over them, since those of lib/prelude.fs are --float f32's.
\ A number: byte 0 the exponent's hundreds and tens, byte 1 its units (high nibble) and the
\ sign (8 = negative), bytes 2-7 twelve digits, the first not 0 (all 0 for zero); the
\ exponent e (the number is d.ddd... * 10^e) is e, or 1000 + e when it is negative.

10 TO PRECISION
: FLOATS ( n1 -- n2 ) 8 * ;
: FLOAT+ ( addr1 -- addr2 ) 8 + ;
: FALIGN ( -- ) ;
: FALIGNED ( addr -- addr ) ;
: FNIP ( F: r1 r2 -- r2 ) FSWAP FDROP ;
: FTUCK ( F: r1 r2 -- r2 r1 r2 ) FSWAP FOVER ;
CREATE (FT) 8 ALLOT
: FROT ( F: r1 r2 r3 -- r2 r3 r1 ) (FT) F! FSWAP (FT) F@ FSWAP ;
: FMAX ( F: r1 r2 -- r3 ) FOVER FOVER F< IF FSWAP THEN FDROP ;
: FMIN ( F: r1 r2 -- r3 ) FOVER FOVER F< 0= IF FSWAP THEN FDROP ;
: FTRUNC ( F: r1 -- r2 ) FDUP F0< IF FNEGATE FLOOR FNEGATE ELSE FLOOR THEN ;
\ FROUND: to the nearest integer, halves to the even one, as with --float f32
: FROUND ( F: r1 -- r2 ) FDUP FLOOR FTUCK F- 0.5E F-
  FDUP F0= IF FDROP FDUP 2E FMOD F0= 0= IF 1E F+ THEN EXIT THEN
  F0< 0= IF 1E F+ THEN ;

\ the number in (FB): its exponent, sign and digits
CREATE (FB) 8 ALLOT
: (FB.E) ( -- e ) (FB) C@ DUP 4 RSHIFT 100 * SWAP 15 AND 10 * + (FB) 1+ C@ 4 RSHIFT +
  DUP 500 > IF 1000 - THEN ;
: (FB.NEG) ( -- flag ) (FB) 1+ C@ 8 AND 0<> ;
: (FB.D) ( i -- digit ) DUP 2/ (FB) 2 + + C@ SWAP 1 AND IF 15 AND ELSE 4 RSHIFT THEN ;

\ D>F: exact (a double has at most 10 digits); F>D: rounded toward zero, -11 out of range
: (U>F) ( u -- ) ( F: -- r ) 0 256 UM/MOD S>F 256E F* S>F F+ ;
: D>F ( d -- ) ( F: -- r ) DUP >R DABS (U>F) 65536E F* (U>F) F+ R> 0< IF FNEGATE THEN ;
: F>D ( -- d ) ( F: r -- )
  FTRUNC FDUP FABS 2147483648E F< 0= IF
    FDUP -2147483648E F= IF FDROP -2147483648. EXIT THEN FDROP -11 THROW THEN
  (FB) F! 0. (FB.E) 1+ 0 MAX 0 ?DO D10* I (FB.D) M+ LOOP (FB.NEG) IF DNEGATE THEN ;
\ F>S is (B>S): -32768 to 65535 as with --float f32 (rt_b_tos)

\ REPRESENT: the digits of |r| rounded to the nearest, halves up as BASIC prints: up to 10
\ significant digits, then 0s to fill u (0 is 256). Zero gives 0s, n = 1.
CREATE (FD) 13 ALLOT  VARIABLE (FD.U)
: (FD.UP) ( i -- ) \ add 1 to the digit (FD)+i, with its carry; (FD) is '0'
  BEGIN DUP (FD) + DUP C@ '9' = WHILE '0' SWAP C! 1- REPEAT DUP C@ 1+ SWAP C! DROP ;
: REPRESENT ( c-addr u -- n flag1 flag2 ) ( F: r -- )
  1- 255 AND 1+ (FD.U) !  (FB) F!
  DUP (FD.U) @ '0' FILL
  (FB.NEG) >R
  0 (FB.D) 0= IF DROP 1 R> TRUE EXIT THEN
  '0' (FD) C!  12 0 DO I (FB.D) '0' + (FD) I + 1+ C! LOOP
  (FB.E) 1+ (FD.U) @ 10 MIN ( c-addr n d )
  DUP 1+ (FD) + C@ '5' < 0= IF DUP (FD.UP) THEN
  (FD) C@ '1' = IF SWAP 1+ SWAP (FD) ELSE (FD) 1+ THEN ( c-addr n d src )
  SWAP >R 2 PICK R> MOVE NIP R> TRUE ;
: F. ( F: r -- ) F.DIGITS F.PRECISION REPRESENT F.OUT ;

\ >FLOAT: the forms of --float f32's (lib/prelude.fs, whose >F.SIGN >F.ECHAR >F.EX it uses);
\ as BASIC reads a number, the digits after the tenth are dropped, and a number below 1E-99
\ is 0; false above 9.999999999E99
VARIABLE (FV.ND)  VARIABLE (FV.SC)  VARIABLE (FV.PT)  VARIABLE (FV.DG)
: (FV.SETD) ( digit i -- ) \ digit i of (FB)
  DUP 2/ (FB) 2 + + SWAP 1 AND IF DUP C@ ROT OR SWAP C! ELSE SWAP 4 LSHIFT OVER C@ OR SWAP C! THEN ;
: (FV.CHAR) ( char -- flag ) \ a character of the significand: true if it is one
  DUP '.' = IF DROP (FV.PT) @ IF FALSE ELSE TRUE (FV.PT) ! TRUE THEN EXIT THEN
  '0' - DUP 10 U< 0= IF DROP FALSE EXIT THEN
  TRUE (FV.DG) !
  DUP 0= (FV.ND) @ 0= AND IF DROP (FV.PT) @ IF -1 (FV.SC) +! THEN TRUE EXIT THEN
  (FV.ND) @ 10 < IF (FV.ND) @ (FV.SETD) 1 (FV.ND) +! ELSE DROP THEN
  (FV.PT) @ 0= IF 1 (FV.SC) +! THEN TRUE ;
: >FLOAT ( c-addr u -- flag ) ( F: -- r | )
  (FB) 8 ERASE  0 (FV.ND) !  0 (FV.SC) !  FALSE (FV.PT) !  FALSE (FV.DG) !  0 >F.EX !
  >F.SIGN >R
  BEGIN DUP IF OVER C@ (FV.CHAR) ELSE FALSE THEN WHILE 1 /STRING REPEAT
  DUP IF OVER C@ 32 OR DUP 'e' = SWAP 'd' = OR IF
    1 /STRING >F.SIGN >R
    BEGIN DUP IF OVER C@ >F.ECHAR ELSE FALSE THEN WHILE 1 /STRING REPEAT
    R> IF >F.EX @ NEGATE >F.EX ! THEN
  THEN THEN
  NIP (FV.DG) @ 0= OR IF R> DROP FALSE EXIT THEN
  (FV.ND) @ 0= IF R> DROP (FB) F@ TRUE EXIT THEN
  (FV.SC) @ 1- >F.EX @ +
  DUP 99 > IF DROP R> DROP FALSE EXIT THEN
  DUP -99 < IF DROP R> DROP (FB) 8 ERASE (FB) F@ TRUE EXIT THEN
  DUP 0< IF 1000 + THEN
  100 /MOD 4 LSHIFT SWAP 10 /MOD ROT OR (FB) C!
  4 LSHIFT R> IF 8 OR THEN (FB) 1+ C!  (FB) F@ TRUE ;

\ BASIC's string functions on numbers (the others are in lib/targets/g850/prelude.fs)
: VAL ( c-addr u -- ) ( F: -- r ) (STR>B) ;
: STR$ ( -- c-addr u ) ( F: r -- ) (B>STR) (S$KEEP) ;
: HEX$ ( -- c-addr u ) ( F: r -- ) (HEX$) (S$KEEP) ;
: DMS$ ( -- c-addr u ) ( F: r -- ) (DMS$) (S$KEEP) ;
