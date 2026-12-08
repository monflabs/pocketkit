\ MANDEL: an explorer of the Mandelbrot set.
\ The set is drawn on the left of the screen, 64 x 48 dots, black inside the set and in bands
\ outside, by the number of iterations before the point escapes; the centre and the zoom are
\ on the right. Keys: 8 2 4 6 move up, down, left and right by a quarter of the view, + zooms
\ in, - zooms out (back to the whole set at most), Q quits.
\ Shows: integer Forth for real numbers, in fixed point: a number is kept as n / 4096, and
\ multiplied with M* (32-bit product) and shifts. VALUE and TO for the state, UNLOOP EXIT to
\ leave a loop early, the graphics words PSET and BOXF, and a key loop with CASE. A view of
\ the whole set takes about 10 s; one that shows more of the set's edge takes longer.
\
\ The test draws the whole set, zooms in once (the right half is the main cardioid) and quits.
\ setup keys 27 02
\ expect pixel 0 0 0
\ expect pixel 17 0 1
\ expect pixel 5 3 0
\ expect pixel 30 10 1
\ expect pixel 0 22 0
\ expect pixel 0 24 1
\ expect pixel 40 24 1
\ expect pixel 63 47 1

4096 CONSTANT ONE                       \ 1.0 in fixed point
24 CONSTANT MAX-ITER
64 CONSTANT W  48 CONSTANT H            \ the view, in dots

0 VALUE CENTRE-X  0 VALUE CENTRE-Y      \ the centre of the view
0 VALUE STEP                            \ the distance between two dots
0 VALUE CX  0 VALUE CY  0 VALUE X  0 VALUE Y

\ The product of two fixed-point numbers: (a b) / 4096, from the 32-bit product
: FX* ( a b -- a*b )  M*  SWAP 12 RSHIFT  SWAP 4 LSHIFT OR ;

\ The two largest parts of the set, where the iterations would all run to MAX-ITER: the main
\ cardioid, q (q + x - 1/4) <= y^2 / 4 with q = (x - 1/4)^2 + y^2, and the disc on its left,
\ (x + 1)^2 + y^2 <= 1/16. The cardioid lies within q <= 1: testing that first keeps the
\ product within 16 bits.
: CARDIOID? ( -- flag )
  CX [ ONE 4 / ] LITERAL -  CY DUP FX*                     ( x' y^2 )
  OVER DUP FX* OVER +                                      ( x' y^2 q )
  DUP ONE > IF DROP 2DROP FALSE EXIT THEN
  ROT OVER + FX*  SWAP 2/ 2/  > 0= ;
: BULB? ( -- flag )  CX ONE + DUP FX*  CY DUP FX* +  [ ONE 16 / ] LITERAL > 0= ;

\ Iterate z <- z^2 + c from z = 0; the number of steps before |z| > 2, or MAX-ITER
: ESCAPE ( -- n )
  CARDIOID? BULB? OR IF MAX-ITER EXIT THEN
  0 TO X  0 TO Y
  MAX-ITER 0 DO
    X DUP FX*  Y DUP FX*                            ( x^2 y^2 )
    2DUP + [ 4 ONE * ] LITERAL U> IF 2DROP I UNLOOP EXIT THEN
    - CX +  X Y FX* 2* CY + TO Y  TO X
  LOOP MAX-ITER ;

\ Black inside the set; outside, grey (every other dot) where the number of iterations is odd
\ and above 3, which draws bands around the set
: DOT? ( n x y -- flag )
  + 1 AND  OVER 3 > AND  OVER 1 AND AND  SWAP MAX-ITER = OR ;

\ When the view is centred on the real axis, the set is symmetric: compute the top half and
\ draw each dot twice
: ROWS ( -- n )  CENTRE-Y IF H ELSE H 2/ 1+ THEN ;
: DRAW-SET
  0 0 W 1- H 1- 0 GMODE BOXF 1 GMODE
  ROWS 0 DO
    CENTRE-Y  I H 2/ - STEP * -  TO CY           \ y grows upward
    W 0 DO
      CENTRE-X  I W 2/ - STEP * +  TO CX
      ESCAPE I J DOT? IF
        I J PSET  CENTRE-Y 0= J 0<> AND IF I H J - PSET THEN
      THEN
    LOOP
  LOOP ;

\ A fixed-point number with 4 decimals
: .FX ( n -- )
  DUP 0< IF ." -" ELSE ." +" THEN  ABS
  ONE /MOD 0 .R  ." ."  10000 ONE */ 0 <# # # # # #> TYPE ;

: INFO
  11 0 AT-XY ." MANDELBROT"
  11 1 AT-XY ." X" CENTRE-X .FX
  11 2 AT-XY ." Y" CENTRE-Y .FX
  11 3 AT-XY ." ZOOM " 205 STEP / 0 .R ." X   "
  11 4 AT-XY ." 8246 MOVE"
  11 5 AT-XY ." +- ZOOM Q" ;

: MOVE-BY ( dx dy -- )  STEP W 4 / * TUCK * +TO CENTRE-Y  * +TO CENTRE-X ;

: MAIN
  PAGE
  [ ONE 6 10 */ NEGATE ] LITERAL TO CENTRE-X  0 TO CENTRE-Y  205 TO STEP   \ 3.2 wide
  BEGIN
    DRAW-SET INFO
    KEY CASE
      '8' OF  0  1 MOVE-BY ENDOF
      '2' OF  0 -1 MOVE-BY ENDOF
      '4' OF -1  0 MOVE-BY ENDOF
      '6' OF  1  0 MOVE-BY ENDOF
      '+' OF  STEP 2/ 1 MAX TO STEP ENDOF
      '-' OF  STEP 2* 205 MIN TO STEP ENDOF
      'Q' OF  EXIT ENDOF
      'q' OF  EXIT ENDOF
    ENDCASE
  AGAIN ;
