\ PIE: where the money goes, as a pie chart.
\ Type up to 5 items as NAME,AMOUNT (an empty line ends the list). The program draws a pie
\ chart, each slice filled with its own pattern, and a legend: the pattern, the name and the
\ share in percent, and the total. A key ends the program.
\ The amounts stay in BASIC's array A(), for a BASIC program to use.
\ Shows: the graphics words CIRCLE, LINE, BOX and PAINT (its 5 patterns), BASIC's numbers for
\ the angles (FSIN, FCOS in DEGREE, with --float bcd) and BASIC's arrays (DIM, B! and B@ with an index).
\ pkforth --float bcd
\
\ The test: a month's budget of 1900.
\ setup keys 05 04 16 06 18 3D 35 24 28 0C 32 32 0B 18 34 2D 24 28 13 09 05 18 2D 2E 24 28 0C 08 16 18 2C 35 24 28 0A 09 14 04 18 2D 35 24 28 28
\ expect text 0 10 "RENT       45%"
\ expect text 1 10 "FOOD       22%"
\ expect text 2 10 "CAR        12%"
\ expect text 3 10 "FUN         8%"
\ expect text 4 10 "SAVE       13%"
\ expect text 5 10 "TOTAL 1900"
\ expect pixel 23 0 1
\ expect pixel 23 46 1
\ expect pixel 30 45 1
\ expect pixel 36 18 1
\ expect pixel 36 19 0
\ expect pixel 52 11 1
\ expect pixel 53 11 0

CREATE BUF 24 ALLOT
CREATE NAMES 5 8 * ALLOT  CREATE NAME-LENGTHS 5 ALLOT
VARIABLE ITEMS

23 CONSTANT R  23 CONSTANT CX  23 CONSTANT CY    \ the pie

: NAME ( i -- c-addr u )  DUP 8 * NAMES +  SWAP NAME-LENGTHS + C@ ;

\ Cut a line at its comma: "x,y" gives "x" and "y"
: SPLIT ( c-addr u -- c-addr1 u1 c-addr2 u2 )
  2DUP S" ," SEARCH 0= IF 2DROP 0 0 EXIT THEN
  2SWAP 2 PICK - 2SWAP 1 /STRING ;

: ADD-ITEM ( c-addr u -- )                          \ the name; the amount is on the float stack
  ITEMS @ B! A()
  6 MIN  DUP ITEMS @ NAME-LENGTHS + C!  ITEMS @ 8 * NAMES + SWAP MOVE
  1 ITEMS +! ;

: READ-ITEMS
  0 ITEMS !  BERASE A()  4 DIM A()
  BEGIN
    ITEMS @ 5 < IF ." ?" BUF 20 ACCEPT CR ELSE 0 THEN
  DUP WHILE
    BUF SWAP SPLIT VAL
    FDUP 0E F> IF ADD-ITEM ELSE FDROP 2DROP ." NAME,AMOUNT > 0" CR THEN
  REPEAT DROP ;

\ T: the total
: TOTAL  0E  ITEMS @ 0 ?DO I B@ A() F+ LOOP  B! T ;

\ The point at radius r and at the angle on the float stack, in degrees clockwise from the top
: ROUNDED ( F: r -- ) ( -- n )  0.5E F+ FLOOR F>S ;
: POINT-AT ( r -- x y ) ( F: angle -- )
  DUP S>F FOVER FSIN F* ROUNDED CX +
  SWAP S>F FSWAP FCOS F* ROUNDED CY SWAP - ;

\ S: the angle where slice i starts; slice i is 360 A(i)/T degrees wide
: SLICE ( i -- ) ( F: -- degrees )  B@ A() 360E F* B@ T F/ ;

: PIE
  CX CY R CIRCLE
  ITEMS @ 1 > IF                                     \ the edges first: PAINT needs them
    0E B! S
    ITEMS @ 0 DO  CX CY  B@ S R POINT-AT  LINE  I SLICE B@ S F+ B! S  LOOP
  THEN
  0E B! S
  ITEMS @ 0 DO
    I SLICE FDUP 8E F> IF                          \ wide enough to fill
      FDUP 2E F/ B@ S F+  R 3 5 */ POINT-AT  I 1+ PAINT
    THEN
    B@ S F+ B! S
  LOOP ;

\ The legend: the pattern in a box, the name and the share, on text rows 0-4; the total below
: PERCENT ( i -- n )  B@ A() 100E F* B@ T F/ ROUNDED ;
: LEGEND
  ITEMS @ 0 ?DO
    50 I 8 * 1+  56 I 8 * 6 +  BOX   52 I 8 * 3 + I 1+ PAINT
    10 I AT-XY  I NAME TYPE  20 I AT-XY  I PERCENT 3 .R ." %"
  LOOP
  10 5 AT-XY ." TOTAL " B@ T STR$ TYPE ;

: MAIN
  PAGE ." PIE CHART: NAME,AMOUNT" CR
  READ-ITEMS  ITEMS @ 0= IF EXIT THEN
  TOTAL PAGE DEGREE PIE LEGEND
  KEY DROP ;
