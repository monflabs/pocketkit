\ prelude.fs - Forth850 words that are written in Forth.
\ Compiled before every program; a word ends up in the output only if the program uses it.
\ Definitions follow Forth850 v1.4 (c) 2022 Robert van Engelen, BSD 3-Clause License.

32 CONSTANT BL
-1 CONSTANT TRUE
0 CONSTANT FALSE

: DECIMAL 10 BASE ! ;
: HEX 16 BASE ! ;

\ pictured numeric output in a buffer of its own: 40 bytes, more over 16-bit cells (2 x bits + 2)
0 VALUE HP
1 CELLS 16 * 2 + 40 MAX CONSTANT (HOLD-SIZE)  CREATE HOLD-AREA (HOLD-SIZE) ALLOT
: <# [ HOLD-AREA (HOLD-SIZE) + ] LITERAL TO HP ;
: HOLD HP 1- DUP TO HP C! ;
: HOLDS BEGIN DUP WHILE 1- 2DUP + C@ HOLD REPEAT 2DROP ;
: # 0 BASE @ UM/MOD >R BASE @ UM/MOD SWAP DUP 9 > IF 7 + THEN '0' + HOLD R> ;
: #S BEGIN # 2DUP D0= UNTIL ;
: SIGN 0< IF '-' HOLD THEN ;
: #> 2DROP HP [ HOLD-AREA (HOLD-SIZE) + ] LITERAL OVER - ;

: SPACES DUP 0< IF DROP EXIT THEN 0 ?DO SPACE LOOP ;
: D.R -ROT TUCK DABS <# #S ROT SIGN #> ROT OVER - SPACES TYPE ;
: D. 0 D.R SPACE ;
: U.R 0 SWAP D.R ;
: U. 0 D. ;
: .R SWAP S>D ROT D.R ;
: . S>D D. ;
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

\ floating point: IEEE 754 single precision, two cells like a double (the high cell on top),
\ computed by Forth850's library (rt/z80/fmath_*.asm, from mathr.asm). F+ F- F* F/ FTRUNC
\ FLOOR FROUND FNEGATE FABS D>F F>D >FLOAT REPRESENT are primitives. Without negative zero,
\ infinities and NaNs, the comparisons are those of doubles, as in Forth850.
: F= ( r1 r2 -- flag ) D= ;
: F0= ( r -- flag ) D0= ;
: F0< ( r -- flag ) D0< ;
: F< ( r1 r2 -- flag ) DUP 3 PICK AND 0< IF 2SWAP THEN D< ;
: FMAX ( r1 r2 -- r3 ) 2OVER 2OVER F< IF 2SWAP THEN 2DROP ;
: FMIN ( r1 r2 -- r3 ) 2OVER 2OVER F< INVERT IF 2SWAP THEN 2DROP ;
: S>F ( n -- r ) S>D D>F ;
: F>S ( r -- n ) F>D D>S ;
7 VALUE PRECISION
\ F. writes the digits in a 32-byte buffer of its own (Forth850: at HERE), so it uses
\ PRECISION between 1 and 32
CREATE F.DIGITS 32 ALLOT
: F.PRECISION ( -- u ) PRECISION 1 MAX 32 MIN ;
: F. ( r -- )
  F.DIGITS F.PRECISION REPRESENT DROP IF '-' EMIT THEN
  DUP 0 F.PRECISION 1+ WITHIN IF
    F.DIGITS OVER TYPE '.' EMIT
    F.DIGITS OVER + F.PRECISION ROT - '0' -TRIM TYPE SPACE EXIT
  THEN
  F.DIGITS C@ EMIT '.' F.DIGITS C! F.DIGITS F.PRECISION '0' -TRIM TYPE 'E' EMIT 1- . ;
