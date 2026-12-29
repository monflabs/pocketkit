\ prelude.fs - Forth850 words that are written in Forth.
\ Compiled before every program; a word ends up in the output only if the program uses it.
\ Definitions follow Forth850 v1.4 (c) 2022 Robert van Engelen, BSD 3-Clause License.

32 CONSTANT BL
-1 CONSTANT TRUE
0 CONSTANT FALSE

: DECIMAL 10 BASE ! ;
: HEX 16 BASE ! ;

\ pictured numeric output in a buffer of its own: 40 bytes, more over 16-bit cells (2 x bits + 2)
\ (HP follows the buffer: the address of the buffer's end is HP's, and keeps no other data)
1 CELLS 16 * 2 + 40 MAX CONSTANT (HOLD-SIZE)  CREATE HOLD-AREA (HOLD-SIZE) ALLOT
0 VALUE HP
: <# [ HOLD-AREA (HOLD-SIZE) + ] LITERAL TO HP ;
: HOLD HP 1- DUP TO HP C! ;
: HOLDS BEGIN DUP WHILE 1- 2DUP + C@ HOLD REPEAT 2DROP ;
: # 0 BASE @ UM/MOD >R BASE @ UM/MOD SWAP DUP 9 > IF 7 + THEN '0' + HOLD R> ;
: #S BEGIN # 2DUP D0= UNTIL ;
: SIGN 0< IF '-' HOLD THEN ;
: #> 2DROP HP [ HOLD-AREA (HOLD-SIZE) + ] LITERAL OVER - ;

: SPACES DUP 0< IF DROP EXIT THEN 0 ?DO SPACE LOOP ;
: D.R -ROT TUCK DABS <# #S ROT SIGN #> ROT OVER - SPACES TYPE ;
: D. TUCK DABS <# #S ROT SIGN #> TYPE SPACE ;
: U.R 0 SWAP D.R ;
: .R SWAP S>D ROT D.R ;
\ (.) ( n u -- ) print u, after a minus if n is negative, and a space. For a single number, one
\ division gives a digit (two in #); the text is made in the same buffer, from its end down.
: (.) ( n u -- )
  [ HOLD-AREA (HOLD-SIZE) + 1- ] LITERAL BL OVER C! SWAP                      ( n addr u )
  BEGIN 0 BASE @ UM/MOD SWAP DUP 9 > IF 7 + THEN '0' + ROT 1- TUCK C! SWAP DUP 0= UNTIL DROP
  SWAP 0< IF 1- '-' OVER C! THEN
  [ HOLD-AREA (HOLD-SIZE) + ] LITERAL OVER - TYPE ;
: U. 0 SWAP (.) ;
: . DUP ABS (.) ;
: ? @ . ;

\ >DIGIT ( char -- n ) the value of a digit of BASE, or -1
: >DIGIT
  DUP 58 < IF 48 - ELSE 32 OR DUP 97 < IF DROP -1 ELSE 87 - THEN THEN
  DUP BASE @ U< 0= IF DROP -1 THEN ;

\ >NUMBER ( ud1 c-addr1 u1 -- ud2 c-addr2 u2 ) convert digits of BASE, stop at the first non-digit
: >NUMBER
  BEGIN DUP WHILE
    OVER C@ >DIGIT DUP 0< IF DROP EXIT THEN
    >R 2SWAP BASE @ * >R BASE @ UM* R> + R> M+ 2SWAP
    1- SWAP CHAR+ SWAP
  REPEAT ;

\ stack
: ROLL ( xu ... x0 u -- xu-1 ... x0 xu ) ?DUP IF SWAP >R 1- RECURSE R> SWAP THEN ;
: 2ROT ( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 ) 2>R 2SWAP 2R> 2SWAP ;
: .S ( -- ) DEPTH 0 ?DO DEPTH I - 1- PICK . LOOP ;

\ double
: DMAX ( d1 d2 -- d3 ) 2OVER 2OVER D< IF 2SWAP THEN 2DROP ;
: DMIN ( d1 d2 -- d3 ) 2OVER 2OVER D< 0= IF 2SWAP THEN 2DROP ;
\ UM*/MOD ( ud1 u1 u2 -- u3 ud2 ) ud1*u1/u2 with a triple-cell product, remainder u3
: UM*/MOD
  >R TUCK UM* 2SWAP UM* SWAP >R ROT 0 SWAP 0 D+ ROT + R> -ROT     ( t0 t1 t2 )
  R@ UM/MOD -ROT R> UM/MOD ROT ;
\ M*/ ( d1 n1 n2 -- d2 ) d1*n1/n2 with a triple-cell product, rounded toward zero
: M*/ 2DUP XOR 3 PICK XOR >R ABS >R ABS >R DABS R> R> UM*/MOD ROT DROP R> 0< IF DNEGATE THEN ;

\ strings
: /STRING ( c-addr1 u1 n -- c-addr2 u2 ) ROT OVER + -ROT - ;
: ERASE ( c-addr u -- ) 0 FILL ;
: BLANK ( c-addr u -- ) BL FILL ;
: NEXT-CHAR ( c-addr1 u1 -- c-addr2 u2 char ) OVER C@ >R 1 /STRING R> ;
\ COMPARE ( c-addr1 u1 c-addr2 u2 -- -1|0|1 )
: COMPARE
  ROT 2DUP SWAP - >R MIN 0 ?DO
    OVER I + C@ OVER I + C@ - ?DUP IF NIP NIP 0< 2* 1+ R> DROP UNLOOP EXIT THEN
  LOOP 2DROP R> DUP IF 0< 2* 1+ THEN ;
: S= ( c-addr1 u1 c-addr2 u2 -- flag ) COMPARE 0= ;
\ SEARCH ( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )
: SEARCH
  2>R 2DUP BEGIN DUP R@ < 0= WHILE
    OVER R@ 2R@ COMPARE 0= IF 2SWAP 2DROP 2R> 2DROP TRUE EXIT THEN
    1 /STRING
  REPEAT 2DROP 2R> 2DROP FALSE ;
\ char = BL matches 00h-20h (white space and control characters)
: (CMATCH) ( c char -- flag ) DUP BL = IF DROP 33 U< ELSE = THEN ;
: CHOP ( c-addr u1 char -- c-addr u2 ) \ truncate at the first matching char
  OVER 0 ?DO 2 PICK I + C@ OVER (CMATCH) IF 2DROP I UNLOOP EXIT THEN LOOP DROP ;
: TRIM ( c-addr1 u1 char -- c-addr2 u2 ) \ remove leading matching chars
  >R BEGIN DUP WHILE OVER C@ R@ (CMATCH) WHILE 1 /STRING REPEAT THEN R> DROP ;
: -TRIM ( c-addr u1 char -- c-addr u2 ) \ remove trailing matching chars
  >R BEGIN DUP WHILE 2DUP + 1- C@ R@ (CMATCH) WHILE 1- REPEAT THEN R> DROP ;
: -TRAILING ( c-addr u1 -- c-addr u2 ) BL -TRIM ;

\ floating point: IEEE 754 single precision (binary32), complete: -0, subnormal numbers,
\ infinities and NaN. A float is two cells like a double (the high cell on top). F+ F- F* F/
\ FTRUNC FLOOR FROUND FNEGATE FABS D>F F>D are primitives (rt/CPU/fmath*.asm, src/fmath.c
\ at compile time, the same bits); the rest is here, from them, so that every processor
\ gives the same results. These are the words of --float f32; the other formats redefine
\ every float word in lib/float/ (and FCONSTANT FVARIABLE FLITERAL F, are the compiler's).
: FDUP ( r -- r r ) 2DUP ;
: FDROP ( r -- ) 2DROP ;
: FSWAP ( r1 r2 -- r2 r1 ) 2SWAP ;
: FOVER ( r1 r2 -- r1 r2 r1 ) 2OVER ;
: FROT ( r1 r2 r3 -- r2 r3 r1 ) 2ROT ;
: FNIP ( r1 r2 -- r2 ) 2SWAP 2DROP ;
: FTUCK ( r1 r2 -- r2 r1 r2 ) 2SWAP 2OVER ;
: FDEPTH ( -- +n ) DEPTH 2/ ;
: F@ ( a-addr -- r ) 2@ ;
: F! ( r a-addr -- ) 2! ;
: FLOATS ( n1 -- n2 ) 2* CELLS ;
: FLOAT+ ( a-addr1 -- a-addr2 ) [ 2 CELLS ] LITERAL + ;
: FALIGN ( -- ) ALIGN ;
: FALIGNED ( addr -- a-addr ) ALIGNED ;
: F.NAN? ( r -- flag ) $7FFF AND DUP $7F80 = IF DROP 0<> ELSE NIP $7F80 > THEN ;
: F.FINITE? ( r -- flag ) NIP $7F80 AND $7F80 <> ;
: F0= ( r -- flag ) $7FFF AND OR 0= ;
\ the comparisons: (FCMP) gives -1, 0 or 1 as r1 is below, equal to or above r2, 2 if one is a
\ NaN (a routine of each processor, rt/CPU/fcmp.asm)
: F= ( r1 r2 -- flag ) (FCMP) 0= ;
: F<> ( r1 r2 -- flag ) (FCMP) 0<> ;
: F< ( r1 r2 -- flag ) (FCMP) -1 = ;
: F> ( r1 r2 -- flag ) (FCMP) 1 = ;
: F<= ( r1 r2 -- flag ) (FCMP) 1+ 2 U< ;
: F>= ( r1 r2 -- flag ) (FCMP) 2 U< ;
: F0< ( r -- flag ) 2DUP F.NAN? IF 2DROP FALSE EXIT THEN DUP 0< IF $7FFF AND OR 0<> EXIT THEN 2DROP FALSE ;
: FMAX ( r1 r2 -- r3 ) 2OVER 2OVER F< IF 2SWAP THEN 2DROP ;
: FMIN ( r1 r2 -- r3 ) 2OVER 2OVER F< INVERT IF 2SWAP THEN 2DROP ;
: S>F ( n -- r ) S>D D>F ;
: F>S ( r -- n ) F>D D>S ;

\ Exact decimal conversions, for >FLOAT (REPRESENT's are F.SCALE's): unsigned integers of BN# bytes, the
\ lowest byte first, so that they are the same whatever the cell width. Every operation
\ works on the first BN.L bytes. A / B gives Q and the remainder in A.
28 CONSTANT BN#
VARIABLE BN.L  VARIABLE BN.STK  VARIABLE BN.N  VARIABLE BN.C  VARIABLE BN.W
CREATE BN.A BN# ALLOT  CREATE BN.B BN# ALLOT  CREATE BN.Q BN# ALLOT
: BN.SET ( u a -- ) DUP BN# ERASE C! ; \ u < 256
: BN0= ( a -- flag ) TRUE BN.L @ 0 DO OVER I + C@ IF DROP FALSE THEN LOOP NIP ;
: BN*S ( a u -- ) \ a := a*u, u < 256
  0 BN.L @ 0 DO ( a u c ) 2 PICK I + >R R@ C@ 2 PICK * + DUP 255 AND R> C! 8 RSHIFT LOOP 2DROP DROP ;
: BN+S ( a u -- ) \ a := a+u, u < 256
  SWAP BN.L @ 0 DO ( c a ) DUP I + >R R@ C@ ROT + DUP 255 AND R> C! 8 RSHIFT SWAP LOOP 2DROP ;
: BN/S ( a u -- r ) \ a := a/u and r the remainder, u < 128
  0 0 BN.L @ 1- DO ( a u r ) 8 LSHIFT 2 PICK I + C@ OR OVER /MOD 3 PICK I + C! -1 +LOOP NIP NIP ;
: BN2* ( a -- ) 0 BN.L @ 0 DO ( a c ) OVER I + >R R@ C@ 2* OR DUP 255 AND R> C! 8 RSHIFT LOOP 2DROP ;
: BN2/ ( a -- ) 0 0 BN.L @ 1- DO ( a c ) OVER I + >R R@ C@ DUP 1 RSHIFT ROT 7 LSHIFT OR R> C! 1 AND -1 +LOOP 2DROP ;
: BN.SHL ( a n -- ) \ a := a*2^n
  8 /MOD ?DUP IF 2 PICK DUP 2 PICK + BN.L @ 3 PICK - MOVE 2 PICK SWAP ERASE THEN
  0 ?DO DUP BN2* LOOP DROP ;
: BN- ( a b -- ) \ a := a-b, b <= a
  0 BN.L @ 0 DO ( a b w ) 2 PICK I + C@ SWAP - OVER I + C@ - DUP 255 AND 3 PICK I + C! 8 RSHIFT 1 AND LOOP
  DROP 2DROP ;
: BN< ( a b -- flag )
  0 BN.L @ 1- DO OVER I + C@ OVER I + C@ 2DUP <> IF < NIP NIP UNLOOP EXIT THEN 2DROP -1 +LOOP 2DROP FALSE ;
: BN.BITS ( a -- n ) \ the number of bits, 0 for 0
  0 BN.L @ 1- DO DUP I + C@ ?DUP IF NIP I 8 * SWAP BEGIN ?DUP WHILE 1 RSHIFT SWAP 1+ SWAP REPEAT UNLOOP EXIT THEN
  -1 +LOOP DROP 0 ;
: BN.MSUB ( j q -- flag ) \ A[j...] := A[j...] - q*B, B of BN.N bytes; flag: it went negative
  0 BN.C ! 0 BN.W ! SWAP BN.A + SWAP
  BN.N @ 0 DO
    DUP I BN.B + C@ * BN.C @ + DUP 8 RSHIFT BN.C ! 255 AND BN.W @ +
    2 PICK I + DUP >R C@ SWAP - DUP 255 AND R> C! 8 RSHIFT 1 AND BN.W !
  LOOP DROP
  BN.N @ + DUP >R C@ BN.C @ - BN.W @ - DUP 255 AND R> C! 0< ;
: BN.MADD ( j -- flag ) \ A[j...] := A[j...] + B; flag: a carry out of the top
  BN.A + 0 BN.N @ 0 DO I BN.B + C@ + OVER I + DUP >R C@ + DUP 255 AND R> C! 8 RSHIFT LOOP
  SWAP BN.N @ + DUP >R C@ + DUP 255 AND R> C! 8 RSHIFT ;
: BN.DIV ( -- flag ) \ Q := A/B, and A the remainder (both A and B times 2^0..7); false if Q
  \ would need more than 32 bits. Long division by bytes (Knuth's algorithm D): B is shifted
  \ until its top bit is set, so that the top bytes give each byte of Q, or at most 2 more.
  0 BN.Q BN.SET
  BN.B BN.BITS DUP NEGATE 7 AND DUP BN.A SWAP BN.SHL DUP BN.B SWAP BN.SHL + 8 / BN.N !
  BN.A 4 + BN.B BN< 0= IF FALSE EXIT THEN
  0 3 DO
    BN.A I BN.N @ + + DUP C@ 8 LSHIFT SWAP 1- C@ OR 0 BN.B BN.N @ 1- + C@ UM/MOD NIP 255 MIN
    I OVER BN.MSUB IF BEGIN 1- I BN.MADD UNTIL THEN BN.Q I + C!
  -1 +LOOP TRUE ;
: BN.POW5 ( a n -- ) \ a := a*5^n
  3 /MOD 0 ?DO OVER 125 BN*S LOOP 0 ?DO DUP 5 BN*S LOOP DROP ;
: BN.RSHB ( n -- ) \ Q := Q/256^n; a non-zero byte dropped sets BN.STK
  BN.L @ MIN DUP 0 ?DO BN.Q I + C@ IF TRUE BN.STK ! THEN LOOP
  BN.Q OVER + BN.Q BN.L @ 3 PICK - MOVE BN.Q BN.L @ + OVER - SWAP ERASE ;
: BN.RSH ( j -- ) \ Q := Q/2^j, j > 0, rounded to the nearest, ties to even; BN.STK: bits
  \ under Q
  1- 8 /MOD BN.RSHB
  0 SWAP 1+ 0 DO BN.STK @ OR BN.STK ! BN.Q C@ 1 AND BN.Q BN2/ LOOP
  IF BN.STK @ BN.Q C@ 1 AND OR ELSE FALSE THEN IF BN.Q 1 BN+S THEN ;
: BN.BYTES ( bits -- ) 8 / 3 + BN# 4 - MIN BN.L ! ; \ BN.L for numbers of up to bits

\ >FLOAT: an optional sign, decimal digits with at most one point (at least one digit), then
\ optionally an exponent: E, e, D or d, an optional sign and digits (maybe none). The first
\ 9 significant digits make an integer N (the others count as 0s), and the result is the
\ float nearest N * 10^exponent, ties to even; false if that is infinite. As src/fmath.c's
\ fmath_atof(), which reads the literals.
VARIABLE >F.ND  VARIABLE >F.SC  VARIABLE >F.PT  VARIABLE >F.DG  VARIABLE >F.EX
: >F.DIGIT ( char -- u flag ) '0' - DUP 10 U< ;
: >F.CHAR ( char -- flag ) \ a character of the significand: true if it is one
  DUP '.' = IF DROP >F.PT @ IF FALSE ELSE TRUE >F.PT ! TRUE THEN EXIT THEN
  >F.DIGIT 0= IF DROP FALSE EXIT THEN
  TRUE >F.DG !
  >F.ND @ 9 < IF
    BN.A 10 BN*S BN.A SWAP BN+S BN.A BN0= 0= IF 1 >F.ND +! THEN
    >F.PT @ IF -1 >F.SC +! THEN
  ELSE DROP >F.PT @ 0= IF 1 >F.SC +! THEN THEN TRUE ;
: >F.ECHAR ( char -- flag ) \ an exponent digit: true if it is one
  >F.DIGIT IF >F.EX @ 10 * + 999 MIN >F.EX ! TRUE ELSE DROP FALSE THEN ;
: >F.SIGN ( c-addr u -- c-addr' u' flag ) \ skip a + or -: flag true for -
  DUP IF OVER C@ DUP '-' = SWAP '+' = OR IF OVER C@ '-' = >R 1 /STRING R> EXIT THEN THEN FALSE ;
: >F.MAKE ( e10 -- r flag ) \ the float nearest A * 10^e10, A not 0; flag false if infinite
  DUP 38 > IF DROP 0. FALSE EXIT THEN
  DUP -54 < IF DROP 0. TRUE EXIT THEN
  FALSE BN.STK !
  DUP 0< IF \ A / 5^-e10, its quotient made of 31 or 32 bits, then * 2^(e10-k)
    DUP NEGATE 7 3 */ 40 + BN.BYTES 1 BN.B BN.SET BN.B OVER NEGATE BN.POW5
    31 BN.A BN.BITS BN.B BN.BITS - - DUP 0< IF BN.B OVER NEGATE ELSE BN.A OVER THEN BN.SHL
    - BN.DIV DROP BN.A BN0= 0= BN.STK !
  ELSE \ A * 5^e10 * 2^e10, exact
    DUP 7 3 */ 56 + BN.BYTES BN.A OVER BN.POW5 BN.A BN.Q BN# MOVE
  THEN ( e2: |r| = Q * 2^e2, and BN.STK if anything is under Q )
  BN.Q BN.BITS TUCK + 126 + SWAP 24 - SWAP ( j E )
  DUP 1 < IF 1 SWAP - + 1 THEN
  SWAP DUP 0> IF BN.RSH ELSE NEGATE BN.Q SWAP BN.SHL THEN
  DUP 254 > IF DROP 0. FALSE EXIT THEN
  1- 128 * BN.Q 2 + C@ + BN.Q 3 + C@ 256 * + BN.Q C@ BN.Q 1+ C@ 256 * + SWAP
  DUP $7F80 < ;
: >FLOAT ( c-addr u -- r true | false )
  5 BN.L ! 0 BN.A BN.SET
  0 >F.ND !  0 >F.SC !  FALSE >F.PT !  FALSE >F.DG !  0 >F.EX !
  >F.SIGN >R
  BEGIN DUP IF OVER C@ >F.CHAR ELSE FALSE THEN WHILE 1 /STRING REPEAT
  DUP IF OVER C@ 32 OR DUP 'e' = SWAP 'd' = OR IF
    1 /STRING >F.SIGN >R
    BEGIN DUP IF OVER C@ >F.ECHAR ELSE FALSE THEN WHILE 1 /STRING REPEAT
    R> IF >F.EX @ NEGATE >F.EX ! THEN
  THEN THEN
  NIP >F.DG @ 0= OR IF R> DROP FALSE EXIT THEN
  BN.A BN0= IF 0. TRUE ELSE >F.SC @ >F.EX @ + >F.MAKE THEN
  IF R> IF FNEGATE THEN TRUE ELSE 2DROP R> DROP FALSE THEN ;

\ REPRESENT: the decimal digits of |r| rounded to the nearest, ties to even: up to 9
\ significant digits, then 0s to fill u. An infinity or a NaN writes inf or nan (then
\ spaces), n = 0 and flag2 false. u = 0 is 256, as in Forth850.
VARIABLE RP.A  VARIABLE RP.U  VARIABLE RP.D  VARIABLE RP.E
: F.BITS ( u -- n ) 0 SWAP BEGIN ?DUP WHILE 1 RSHIFT SWAP 1+ SWAP REPEAT ;
: F.LOG10 ( r -- n ) \ about log10 r, r > 0 (the digits are exact whatever this gives):
  \ log2 r = e + f/128, with log2(1+x) about x + x(1-x)/2.9, times 77/256
  DUP 7 RSHIFT 255 AND ?DUP IF 127 - SWAP $7F AND DUP DUP 128 SWAP - * 373 / + ROT DROP
  ELSE $7F AND ?DUP IF NIP F.BITS 16 + ELSE F.BITS THEN 150 - 0 THEN
  77 * 7 RSHIFT SWAP 77 * + 32768 + 8 RSHIFT 128 - ;
: D10* ( d -- d*10 ) D2* 2DUP D2* D2* D+ ;
: RP.DIGITS ( ud -- ud k ) \ the number of its decimal digits, at most 10
  1. 10 0 DO 2OVER 2OVER DU< IF 2DROP I UNLOOP EXIT THEN D10* LOOP 2DROP 10 ;
: D10^ ( u -- ud ) 1. ROT 0 ?DO D10* LOOP ;
: RP.TRY ( r -- r ud true | r false ) \ |r| * 10^(d-1-RP.E) rounded, if it has d digits before
  \ rounding (then 10^d is 10^(d-1) and RP.E one more); otherwise false, with RP.E moved.
  \ F.SCALE (a primitive: rt/CPU/fscale.asm) gives at most 2^32-1, 10 digits
  2DUP RP.D @ 1- RP.E @ - F.SCALE >R 2DUP R> IF 1. D- THEN
  RP.DIGITS NIP NIP RP.D @ - ?DUP IF RP.E +! 2DROP FALSE EXIT THEN
  2DUP RP.D @ D10^ D= IF 2DROP RP.D @ 1- D10^ 1 RP.E +! THEN TRUE ;
: REPRESENT ( r c-addr u -- n flag1 flag2 )
  1- 255 AND 1+ RP.U ! RP.A !
  DUP 0< >R FABS
  2DUP F.FINITE? 0= IF
    RP.A @ RP.U @ BLANK
    F.NAN? IF S" nan" ELSE S" inf" THEN RP.U @ MIN RP.A @ SWAP MOVE
    0 R> FALSE EXIT THEN
  RP.A @ RP.U @ '0' FILL
  2DUP F0= IF 2DROP 1 R> TRUE EXIT THEN
  RP.U @ 9 MIN RP.D !
  2DUP F.LOG10 -46 MAX 38 MIN RP.E !
  BEGIN RP.TRY UNTIL 2SWAP 2DROP
  BASE @ >R DECIMAL <# RP.D @ 0 DO # LOOP #> R> BASE ! RP.A @ SWAP MOVE
  RP.E @ 1+ R> TRUE ;

7 VALUE PRECISION
: SET-PRECISION ( u -- ) TO PRECISION ;
\ F. writes the digits in a 32-byte buffer of its own (Forth850: at HERE), so it uses
\ PRECISION between 1 and 32. F.OUT prints what REPRESENT gives, in every float format.
CREATE F.DIGITS 32 ALLOT
: F.PRECISION ( -- u ) PRECISION 1 MAX 32 MIN ;
: F.OUT ( n flag1 flag2 -- )
  0= IF IF '-' EMIT THEN DROP F.DIGITS C@ 'n' = IF ." nan " ELSE ." inf " THEN EXIT THEN
  IF '-' EMIT THEN
  DUP 0 F.PRECISION 1+ WITHIN IF
    F.DIGITS OVER TYPE '.' EMIT
    F.DIGITS OVER + F.PRECISION ROT - '0' -TRIM TYPE SPACE EXIT
  THEN
  F.DIGITS C@ EMIT '.' F.DIGITS C! F.DIGITS F.PRECISION '0' -TRIM TYPE 'E' EMIT 1- . ;
: F. ( r -- ) F.DIGITS F.PRECISION REPRESENT F.OUT ;
