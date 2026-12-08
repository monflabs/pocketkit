\ STATS: two-variable statistics and the least-squares line, as the STAT mode of a calculator.
\ Type the pairs x,y one per line, and an empty line at the end. The program gives the number
\ of pairs, the means, the line y = a + b x and the correlation coefficient r, then predicts y
\ for each x typed, until an empty line. A use: calibrate a sensor from a few readings (x) of
\ known values (y), then convert new readings.
\ Shows: Forth's floating-point numbers (F+ F* F/, >FLOAT to read them, F. to print them),
\ kept on the data stack as two cells (2DUP 2SWAP 2VARIABLE), and a square root written in
\ Forth with Newton's method.
\
\ The test: a temperature sensor read 112, 204, 301, 395 and 498 at 20, 40, 60, 80 and 100
\ degrees; what is 250?
\ setup keys 2C 2C 2D 18 2D 24 28 2D 24 34 18 34 24 28 2E 24 2C 18 36 24 28 2E 3E 35 18 3D 24 28 34 3E 3D 18 2C 24 24 28 28 2D 35 24 28 28
\ expect text 0 "Y=A+BX  A -2.698285"
\ expect text 1 "B .2076102 R .9998215"
\ expect text 2 "X?250"
\ expect text 3 "Y 49.20427"
\ expect text 4 "X?"

CREATE BUF 24 ALLOT
VARIABLE N
2VARIABLE SX  2VARIABLE SY  2VARIABLE SXX  2VARIABLE SYY  2VARIABLE SXY
2VARIABLE A   2VARIABLE B

: F+! ( r addr -- )  DUP >R 2@ F+ R> 2! ;
: FSQUARE ( r -- r*r )  2DUP F* ;

\ The square root, by Newton's method: g <- (g + r/g) / 2, from g = r
2VARIABLE SQ
: FSQRT ( r -- r' )
  2DUP F0= IF EXIT THEN
  2DUP SQ 2!
  30 0 DO  SQ 2@ 2OVER F/ F+ 0.5E F*  LOOP ;

\ Cut a line at its comma: "x,y" gives "x" and "y"; without a comma, the second is empty
: SPLIT ( c-addr u -- c-addr1 u1 c-addr2 u2 )
  2DUP S" ," SEARCH 0= IF 2DROP 0 0 EXIT THEN
  2SWAP 2 PICK - 2SWAP 1 /STRING ;

: ASK ( -- c-addr u )  BUF 20 ACCEPT CR  BUF SWAP ;
: NUMBER? ( c-addr u -- r true | false )  BL TRIM BL -TRIM >FLOAT ;

: ADD-PAIR ( rx ry -- )
  2OVER 2OVER F* SXY F+!  2DUP FSQUARE SYY F+!  SY F+!
  2DUP FSQUARE SXX F+!  SX F+!  1 N +! ;

\ The sums of squares about the means: Sxx - Sx^2/n, and the like
: N. ( -- r )  N @ S>F ;
: CXX ( -- r )  SXX 2@  SX 2@ FSQUARE N. F/ F- ;
: CYY ( -- r )  SYY 2@  SY 2@ FSQUARE N. F/ F- ;
: CXY ( -- r )  SXY 2@  SX 2@ SY 2@ F* N. F/ F- ;

: RESULTS
  N @ 2 < IF ." 2 PAIRS AT LEAST" CR EXIT THEN
  ." N " N @ .  ." MEANS " SX 2@ N. F/ F.  SY 2@ N. F/ F. CR
  CXY CXX F/ B 2!
  SY 2@  B 2@ SX 2@ F* F-  N. F/ A 2!
  ." Y=A+BX  A " A 2@ F. CR
  ." B " B 2@ F.  ." R " CXY  CXX CYY F* FSQRT F/ F. CR ;

: READ-PAIRS
  BEGIN ." ?" ASK DUP WHILE
    SPLIT NUMBER? IF  >R >R NUMBER? IF R> R> ADD-PAIR ELSE R> R> 2DROP ." ?X" CR THEN
               ELSE 2DROP ." ?Y" CR THEN
  REPEAT 2DROP ;

: PREDICT
  BEGIN ." X?" ASK DUP WHILE
    NUMBER? IF  B 2@ F* A 2@ F+ ." Y " F. CR  ELSE ." ?" CR THEN
  REPEAT 2DROP ;

: MAIN
  PAGE ." STATS: X,Y PER LINE" CR
  0 N !  0E SX 2! 0E SY 2! 0E SXX 2! 0E SYY 2! 0E SXY 2!
  READ-PAIRS RESULTS
  N @ 2 < IF EXIT THEN
  PREDICT ;
