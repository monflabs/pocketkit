\ PIE: where the money goes, as a pie chart.
\ Type up to 5 items as NAME,AMOUNT (an empty line ends the list). The program draws a pie
\ chart, each slice filled with its own pattern, and a legend: the pattern, the name and the
\ share in percent, and the total. A key ends the program.
\ The amounts stay in BASIC's array A(), for a BASIC program to use.
\ Shows: the graphics words CIRCLE, LINE, BOX and PAINT (its 5 patterns), BASIC's numbers for
\ the angles (BSIN, BCOS in DEGREE) and BASIC's arrays (DIM, B! and B@ with an index).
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

: ADD-ITEM ( c-addr u -- )                          \ the name; the amount is on the B-stack
  ITEMS @ B! A()
  6 MIN  DUP ITEMS @ NAME-LENGTHS + C!  ITEMS @ 8 * NAMES + SWAP MOVE
  1 ITEMS +! ;

: READ-ITEMS
  0 ITEMS !  BERASE A()  4 DIM A()
  BEGIN
    ITEMS @ 5 < IF ." ?" BUF 20 ACCEPT CR ELSE 0 THEN
  DUP WHILE
    BUF SWAP SPLIT VAL
    BDUP B# 0 B> IF ADD-ITEM ELSE BDROP 2DROP ." NAME,AMOUNT > 0" CR THEN
  REPEAT DROP ;

\ T: the total
: TOTAL  B# 0  ITEMS @ 0 ?DO I B@ A() B+ LOOP  B! T ;

\ The point at radius r and at the angle on the B-stack, in degrees clockwise from the top
: ROUNDED ( B: r -- ) ( -- n )  B# 0.5 B+ BINT B>S ;
: POINT-AT ( r -- x y ) ( B: angle -- )
  DUP S>B BOVER BSIN B* ROUNDED CX +
  SWAP S>B BSWAP BCOS B* ROUNDED CY SWAP - ;

\ S: the angle where slice i starts; slice i is 360 A(i)/T degrees wide
: SLICE ( i -- ) ( B: -- degrees )  B@ A() B# 360 B* B@ T B/ ;

: PIE
  CX CY R CIRCLE
  ITEMS @ 1 > IF                                     \ the edges first: PAINT needs them
    B# 0 B! S
    ITEMS @ 0 DO  CX CY  B@ S R POINT-AT  LINE  I SLICE B@ S B+ B! S  LOOP
  THEN
  B# 0 B! S
  ITEMS @ 0 DO
    I SLICE BDUP B# 8 B> IF                          \ wide enough to fill
      BDUP B# 2 B/ B@ S B+  R 3 5 */ POINT-AT  I 1+ PAINT
    THEN
    B@ S B+ B! S
  LOOP ;

\ The legend: the pattern in a box, the name and the share, on text rows 0-4; the total below
: PERCENT ( i -- n )  B@ A() B# 100 B* B@ T B/ ROUNDED ;
: LEGEND
  ITEMS @ 0 ?DO
    50 I 8 * 1+  56 I 8 * 6 +  BOX   52 I 8 * 3 + I 1+ PAINT
    10 I AT-XY  I NAME TYPE  20 I AT-XY  I PERCENT 3 .R ." %"
  LOOP
  10 5 AT-XY ." TOTAL " B@ T B>STR TYPE ;

: MAIN
  PAGE ." PIE CHART: NAME,AMOUNT" CR
  READ-ITEMS  ITEMS @ 0= IF EXIT THEN
  TOTAL PAGE DEGREE PIE LEGEND
  KEY DROP ;
