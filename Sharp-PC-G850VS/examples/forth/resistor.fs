\ RESISTOR: choose standard resistors (the E24 series, 1 ohm to 9.1 Mohm) for a circuit.
\ 1: type a resistance (470, 4.7K, 2.2M): the program gives the nearest E24 value, and the best
\ pairs of E24 values in series (+) and in parallel (PAR, //), with their errors.
\ 2: type the input and output voltages of a divider (12,5): it gives the best R1 (top) and R2
\ (bottom), with R2 from 1K to 91K, and the output voltage they give.
\ An empty line goes back to the menu; Q quits.
\ Shows: Forth's floating-point numbers (F* F/ F< FROUND F>S, >FLOAT), a table of floats built
\ when the program starts, a binary search in it, and a search for the best of many pairs.
\
\ The test asks for a divider from 12 V to 5 V (R1 1.8K, R2 1.3K: 5.032 V), then for 5K. The
\ results are those of a search of all the pairs in Python.
\ setup keys 2D 2C 2D 18 35 28 28 2C 35 10 28 28 02
\ expect text 0 "R?5K"
\ expect text 1 "E24 5.1K +2.00%"
\ expect text 2 "SERIES 3K+2K +0.00%"
\ expect text 3 "PAR 7.5K//15K +0.00%"
\ expect text 4 "R?"

CREATE BUF 24 ALLOT
CREATE E24  10 C, 11 C, 12 C, 13 C, 15 C, 16 C, 18 C, 20 C, 22 C, 24 C, 27 C, 30 C,
            33 C, 36 C, 39 C, 43 C, 47 C, 51 C, 56 C, 62 C, 68 C, 75 C, 82 C, 91 C,
24 7 * CONSTANT #VALUES                 \ 7 decades: 1 ohm to 9.1 Mohm
CREATE VALUES #VALUES 2* CELLS ALLOT    \ their values as floats, in ohms, increasing

: VALUE@ ( k -- r )  2* CELLS VALUES + 2@ ;
: FILL-VALUES
  0.1E  7 0 DO
    24 0 DO  I E24 + C@ S>F 2OVER F*  J 24 * I + 2* CELLS VALUES + 2!  LOOP
    10E F*
  LOOP 2DROP ;

\ A value as it is written on a circuit: 4.7, 47, 470, 4.7K… (no decimal if it is 0)
: .OHMS ( k -- )
  24 /MOD  SWAP E24 + C@ 10 /MOD                     ( decade units tens )
  ROT 3 /MOD >R                                      ( units tens place ) ( R: 0 1 2: ohms K M )
  CASE
    0 OF  0 .R  ?DUP IF ." ." 0 .R THEN ENDOF
    1 OF  10 * + 0 .R ENDOF
    2 OF  10 * + 0 .R ." 0" ENDOF
  ENDCASE
  R> CASE 1 OF ." K" ENDOF 2 OF ." M" ENDOF ENDCASE ;

\ The index of the E24 value nearest to r, in ratio: r is nearer to the lower of the two values
\ around it if r^2 < lower x upper
2VARIABLE X
: NEAREST ( r -- k )
  X 2!
  X 2@ 0 VALUE@ F< IF 0 EXIT THEN
  X 2@ #VALUES 1- VALUE@ F< 0= IF #VALUES 1- EXIT THEN
  0 #VALUES 1-                                       ( lo hi )
  BEGIN 2DUP SWAP 1+ > WHILE
    2DUP + 2/  DUP VALUE@ X 2@ F< IF ROT DROP SWAP ELSE NIP THEN
  REPEAT
  OVER VALUE@ 2 PICK VALUE@ F*  X 2@ 2DUP F*  2SWAP F< IF DROP ELSE NIP THEN ;

\ The best pair so far, and its error: |obtained / wanted - 1|
2VARIABLE WANTED
VARIABLE BEST-A  VARIABLE BEST-B  2VARIABLE BEST-ERROR
: START  1E10 BEST-ERROR 2! ;
: CONSIDER ( a b r -- )  \ a b give r
  WANTED 2@ F/ 1E F- FABS  2DUP BEST-ERROR 2@ F<
  IF BEST-ERROR 2! BEST-B ! BEST-A ! ELSE 2DROP 2DROP THEN ;

\ Print obtained / wanted - 1 as a percentage with 2 decimals
: .ERROR ( r -- )
  WANTED 2@ F/ 1E F- 10000E F* FROUND F>S
  DUP 0< IF ." -" ELSE ." +" THEN  ABS 100 /MOD 0 .R ." ." 0 <# # # #> TYPE ." %" ;

: SERIES ( a b -- r )  VALUE@ ROT VALUE@ F+ ;
: PARALLEL ( a b -- r )
  VALUE@ ROT VALUE@ 2OVER 2OVER F* 2ROT 2ROT F+ F/ ;

\ For each value below the resistance, the one nearest to what is missing
: BEST-SERIES
  START
  #VALUES 0 DO
    I VALUE@ WANTED 2@ F< IF
      WANTED 2@ I VALUE@ F- NEAREST  DUP I > 0= IF I SWAP 2DUP SERIES CONSIDER ELSE DROP THEN
    THEN
  LOOP ;

\ For each value above the resistance: 1/R = 1/R1 + 1/R2 gives R2 = R R1 / (R1 - R)
: BEST-PARALLEL
  START
  #VALUES 0 DO
    I VALUE@ WANTED 2@ F< 0= IF
      WANTED 2@ I VALUE@ F*  I VALUE@ WANTED 2@ F- F/ NEAREST
      DUP I < 0= IF I SWAP 2DUP PARALLEL CONSIDER ELSE DROP THEN
    THEN
  LOOP ;

\ Read a resistance: a number, then K or M if it is in kilohms or megohms
: MULTIPLIER ( c-addr u -- c-addr u' n )             \ n: the power of 10
  2DUP + 1- C@ 32 OR  DUP 'k' = IF DROP 1- 3 EXIT THEN  'm' = IF 1- 6 EXIT THEN  0 ;
: OHMS? ( c-addr u -- r true | false )
  MULTIPLIER >R >FLOAT IF  R> 0 ?DO 10E F* LOOP TRUE  ELSE R> DROP FALSE THEN ;

: ASK ( c-addr u -- c-addr' u' )  TYPE BUF 20 ACCEPT CR  BUF SWAP  BL TRIM BL -TRIM ;

: RESISTANCE
  BEGIN S" R?" ASK DUP WHILE
    OHMS? IF
      WANTED 2!
      ." E24 " WANTED 2@ NEAREST DUP .OHMS SPACE VALUE@ .ERROR CR
      BEST-SERIES ." SERIES " BEST-A @ .OHMS ." +" BEST-B @ .OHMS SPACE
        BEST-A @ BEST-B @ SERIES .ERROR CR
      BEST-PARALLEL ." PAR " BEST-A @ .OHMS ." //" BEST-B @ .OHMS SPACE
        BEST-A @ BEST-B @ PARALLEL .ERROR CR
    ELSE ." ?" CR THEN
  REPEAT 2DROP ;

\ Cut a line at its comma: "x,y" gives "x" and "y"
: SPLIT ( c-addr u -- c-addr1 u1 c-addr2 u2 )
  2DUP S" ," SEARCH 0= IF 2DROP 0 0 EXIT THEN
  2SWAP 2 PICK - 2SWAP 1 /STRING ;

\ A divider gives Vout = Vin R2 / (R1 + R2): for each R2 from 1K to 91K, the R1 nearest to
\ R2 (Vin / Vout - 1)
2VARIABLE VIN
: VOUT ( a b -- r )  VALUE@ ROT VALUE@ 2OVER F+ F/ VIN 2@ F* ;
: BEST-DIVIDER
  START
  120 72 DO
    I VALUE@  VIN 2@ WANTED 2@ F/ 1E F-  F* NEAREST  I  2DUP VOUT CONSIDER
  LOOP ;

\ Read "Vin,Vout" into VIN and WANTED; false unless 0 < Vout < Vin
: VOLTAGES? ( c-addr u -- flag )
  SPLIT 2SWAP >FLOAT 0= IF 2DROP FALSE EXIT THEN VIN 2!
  >FLOAT 0= IF FALSE EXIT THEN WANTED 2!
  WANTED 2@ F0< 0=  WANTED 2@ F0= 0= AND  WANTED 2@ VIN 2@ F< AND ;

: .VOLTS ( r -- )  1000E F* FROUND F>S 1000 /MOD 0 .R ." ." 0 <# # # # #> TYPE ;

: DIVIDER
  BEGIN S" VIN,VOUT?" ASK DUP WHILE
    VOLTAGES? IF
      BEST-DIVIDER
      ." R1 " BEST-A @ .OHMS ."  R2 " BEST-B @ .OHMS CR
      ." VOUT " BEST-A @ BEST-B @ VOUT 2DUP .VOLTS SPACE .ERROR CR
    ELSE ." 0 < VOUT < VIN" CR THEN
  REPEAT 2DROP ;

: MAIN
  FILL-VALUES PAGE
  BEGIN
    ." 1 RESISTOR  2 DIVIDER"  KEY
    DUP 'Q' = OVER 'q' = OR IF DROP EXIT THEN  CR
    CASE
      '1' OF RESISTANCE ENDOF
      '2' OF DIVIDER ENDOF
    ENDCASE
  AGAIN ;
