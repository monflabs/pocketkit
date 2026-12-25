\ FUEL: a logbook of a car's fill-ups, kept in the file FUEL.DAT on the RAM disk.
\ 1 adds a fill-up: the odometer (km), the litres and the price paid, the tank filled up each
\ time. 2 gives the report: the distance, the consumption in litres per 100 km, the cost per
\ 100 km, the mean price of a litre and the total spent. 3 lists the fill-ups, 4 deletes the
\ log, Q quits.
\ The consumption is measured from full tank to full tank: the fuel of the first fill-up was
\ burnt before the log started, so it counts only in the money spent and the mean price.
\ The file is text, a fill-up per line as "km,litres,price".
\ Shows: the File-Access words (OPEN-FILE, CREATE-FILE, WRITE-LINE, READ-LINE, CLOSE-FILE,
\ DELETE-FILE) and their iors, CATCH and THROW to leave an action on an error, and BASIC's
\ decimal numbers (--float bcd) for exact sums of money.
\ pkforth --float bcd
\
\ The test logs 3 fill-ups, then asks for the report.
\ setup keys 2C 2C 2D 24 24 24 28 34 35 25 2D 28 3C 3D 25 2C 24 28 2C 2C 2D 36 35 24 28 34 2C 25 3D 28 3C 2E 25 2C 35 28 2C 2C 2E 2E 2C 24 28 34 2E 25 35 28 3C 34 25 34 24 28 2D 02
\ expect text 0 "3 FILL-UPS  1310 KM"
\ expect text 1 "  6.51 L/100 KM"
\ expect text 2 " 11.26 PER 100 KM"
\ expect text 3 " 1.729 PER LITRE"
\ expect text 4 "225.65 SPENT"

CREATE BUF 40 ALLOT
CREATE LINE 40 ALLOT  VARIABLE #LINE   \ the line of a new fill-up
VARIABLE FID
VARIABLE FILL-UPS

: FILE-NAME ( -- c-addr u )  S" FUEL.DAT" ;

\ Report an error of the file words (the ROM's error code) and leave the action
: ?IOR ( ior -- )  ?DUP IF ." FILE ERROR " . CR -1 THROW THEN ;
: OPEN-LOG ( fam -- )  FILE-NAME ROT OPEN-FILE ?IOR FID ! ;
: CLOSE-LOG  FID @ CLOSE-FILE ?IOR ;

\ 10^n, to round a number to n decimals
: SCALE ( n -- ) ( F: -- r )  10E S>F F** ;
: ROUND ( n -- ) ( F: r1 -- r2 )  DUP SCALE F* 0.5E F+ FLOOR SCALE F/ ;

\ Print a number with n decimals, right-aligned in width characters
: .DEC ( width n -- ) ( F: r -- )
  DUP >R ROUND
  FDUP FLOOR STR$  ROT OVER - R@ - 1- SPACES TYPE ." ."
  FDUP FLOOR F-  R@ SCALE F* 0.5E F+ FLOOR F>S
  0 <# R> 0 ?DO # LOOP #> TYPE ;

\ 1: add a fill-up at the end of the file, which is created the first time
: APPEND ( c-addr u -- )  TUCK LINE #LINE @ + SWAP MOVE #LINE +! ;
: ASK ( c-addr u -- )  TYPE BUF 12 ACCEPT CR BUF SWAP APPEND ;
: ADD-FILL-UP
  0 #LINE !
  S" KM? " ASK  S" ," APPEND  S" LITRES? " ASK  S" ," APPEND  S" PRICE? " ASK
  FILE-NAME A/O OPEN-FILE  DUP 148 = IF               \ 94h: no such file
    2DROP FILE-NAME W/O CREATE-FILE
  THEN ?IOR FID !
  LINE #LINE @ FID @ WRITE-LINE ?IOR  CLOSE-LOG ;

\ The next number of a line, up to a comma or the end
: FIELD ( c-addr u -- c-addr' u' ) ( F: -- r )
  2DUP S" ," SEARCH 0= IF 2DROP 2DUP + 0 2SWAP VAL EXIT THEN
  2SWAP 2 PICK - VAL  1 /STRING ;

\ 2: read the log into BASIC's variables: F and O the first and last odometer readings, A and
\ T the litres and money of all the fill-ups, L and C those of all but the first
: READ-LOG
  0 FILL-UPS !  0E B! L  0E B! C  0E B! T  0E B! A
  R/O OPEN-LOG
  BEGIN BUF 40 FID @ READ-LINE ?IOR WHILE
    BUF SWAP FIELD B! K  FIELD B! V  FIELD 2DROP B! P
    B@ V B@ A F+ B! A   B@ P B@ T F+ B! T
    FILL-UPS @ IF  B@ V B@ L F+ B! L  B@ P B@ C F+ B! C  ELSE  B@ K B! F  THEN
    B@ K B! O  1 FILL-UPS +!
  REPEAT DROP CLOSE-LOG ;

: REPORT
  READ-LOG
  FILL-UPS @ 2 < IF ." 2 FILL-UPS AT LEAST" CR EXIT THEN
  FILL-UPS @ . ." FILL-UPS  " B@ O B@ F F- STR$ TYPE ."  KM" CR
  B@ L B@ O B@ F F- F/ 100E F*  6 2 .DEC ."  L/100 KM" CR
  B@ C B@ O B@ F F- F/ 100E F*  6 2 .DEC ."  PER 100 KM" CR
  B@ T B@ A F/  6 3 .DEC ."  PER LITRE" CR
  B@ T  6 2 .DEC ."  SPENT" CR ;

\ 3: the fill-ups, as they are in the file
: LIST-LOG
  R/O OPEN-LOG
  BEGIN BUF 40 FID @ READ-LINE ?IOR WHILE BUF SWAP TYPE CR REPEAT DROP
  CLOSE-LOG ;

\ 4: delete the file
: DELETE-LOG  FILE-NAME DELETE-FILE  DUP 148 = IF DROP 0 THEN ?IOR  ." DELETED" CR ;

: DO-ACTION ( xt -- )
  CATCH IF  FID @ CLOSE-FILE DROP  THEN ;

: MAIN
  PAGE  2048 TO FILE-SIZE-NEW                         \ room for about 100 fill-ups
  BEGIN
    ." 1ADD 2REPORT 3LIST 4DEL"  KEY
    DUP 'Q' = OVER 'q' = OR IF DROP EXIT THEN  CR
    CASE
      '1' OF ['] ADD-FILL-UP DO-ACTION ENDOF
      '2' OF ['] REPORT DO-ACTION ENDOF
      '3' OF ['] LIST-LOG DO-ACTION ENDOF
      '4' OF ['] DELETE-LOG DO-ACTION ENDOF
    ENDCASE
  AGAIN ;
