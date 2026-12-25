\ SUN: sunrise, sunset and day length at a place, and a graph of the day length over the year.
\ Type the latitude (north +), the longitude (east +) in degrees, the time zone in hours
\ (UTC+1: 1) and a date as MM/DD. The program gives the times of sunrise and sunset and the
\ length of the day; a key then draws the length of the day over the year, 0 to 24 hours, with
\ dotted lines at 6, 12 and 18 hours, a tick at the start of each month and a dashed line at the
\ date typed, whose sunrise and sunset are on the top row. A key ends the program.
\ The times are within a few minutes: the declination and the equation of time come from short
\ formulas, and the sun is up when its centre is 0.833 degrees below the horizon (refraction
\ and the sun's radius). Summer time is not applied; add 1 to the time zone for it.
\ Shows: BASIC's decimal numbers and its scientific functions in degrees (--float bcd: DEGREE,
\ FSIN, FCOS, FACOS), BASIC's variables as named registers, and the graphics words (LINE, GPATTERN).
\ pkforth --float bcd
\
\ The test: Paris (48.85 N, 2.35 E, UTC+1) on 8 December.
\ setup keys 34 3D 25 3D 35 28 2D 25 2E 35 28 2C 28 2C 2D 3F 24 3D 28 28 28
\ (the ? at the end of the top row is the dashed line, which no character matches)
\ expect text 0 "RISE 08:32 SET 16:54  ?"
\ expect pixel 68 15 1
\ expect pixel 68 16 0
\ expect pixel 2 31 1
\ expect pixel 140 31 1
\ expect pixel 134 45 1
\ expect pixel 0 23 1
\ expect pixel 1 23 0

CREATE BUF 24 ALLOT

: ASK ( c-addr u -- ) ( F: -- r )  TYPE BUF 12 ACCEPT CR  BUF SWAP VAL ;
: NUM ( c-addr u -- c-addr' u' n )  0 0 2SWAP >NUMBER 2SWAP D>S ;
: .2 ( n -- )  0 <# # # #> TYPE ;

\ The day of the year (1-365) from MM/DD
CREATE STARTS  0 , 31 , 59 , 90 , 120 , 151 , 181 , 212 , 243 , 273 , 304 , 334 ,
: ASK-DATE ( -- n )
  ." DATE MM/DD? " BUF 8 ACCEPT CR
  BUF SWAP NUM >R  1 /STRING NUM NIP NIP  R> 1- 0 MAX 11 MIN CELLS STARTS + @ + ;

\ The sun on day n: D and C, the sine and cosine of its declination, in BASIC's variables.
\ Leaves the cosine of its hour angle at sunrise. S and K are the sine and cosine of the
\ latitude, A the sine of -0.833 degrees.
: SUN ( n -- ) ( F: -- r )
  10 + S>F 0.98630137E F* FCOS -23.44E F*
  FDUP FSIN B! D  FCOS B! C
  B@ A  B@ S B@ D F* F-  B@ K B@ C F* F/ ;

\ The equation of time on day n, in minutes: how far the sun is ahead of the mean sun
: EQUATION-OF-TIME ( n -- ) ( F: -- minutes )
  81 - S>F 0.98630137E F* B! G
  B@ G 2E F* FSIN 9.87E F*  B@ G FCOS 7.53E F* F-  B@ G FSIN 1.5E F* F- ;

\ The hour angle of sunrise in degrees: 0 in a polar night, 180 in a polar day
: HOUR-ANGLE ( F: cos -- angle )
  FDUP 1E F> IF FDROP 0E EXIT THEN
  FDUP -1E F< IF FDROP 180E EXIT THEN
  FACOS ;

\ Print hours as HH:MM, rounded to the minute
: .TIME ( F: hours -- )
  60E F* 0.5E F+ FLOOR F>S  1440 + 1440 MOD  60 /MOD .2 ." :" .2 ;

: ONE-DAY ( n -- )
  DUP EQUATION-OF-TIME B! E
  SUN HOUR-ANGLE 15E F/ B! H                     \ H: half the day, in hours
  12E  B@ L 15E F/ F-  B@ Z F+  B@ E 60E F/ F-  B! O ;  \ O: solar noon, local time
: .RISE-SET  ." RISE " B@ O B@ H F- .TIME  ."  SET " B@ O B@ H F+ .TIME ;
: .DAY  ." DAY " B@ H 2E F* .TIME ;

\ The graph: x 0-143 for the year, y 47 (0 h) to 0 (24 h)
: Y ( F: hours -- ) ( -- y )  47E F* 24E F/ 0.5E F+ FLOOR F>S 47 SWAP - ;
: X ( n -- x )  144 365 */ ;
VARIABLE LAST-Y
: GRID
  $8888 GPATTERN
  4 1 DO  I 6 * S>F Y  >R 0 R@ 143 R> LINE  LOOP
  $FFFF GPATTERN
  12 0 DO  I CELLS STARTS + @ X  DUP 47 SWAP 44 LINE  LOOP ;
: CURVE
  146 0 DO
    I 365 144 */ 1+ SUN HOUR-ANGLE 7.5E F/ Y
    I IF I 2 - LAST-Y @ I 3 PICK LINE THEN  LAST-Y !
  2 +LOOP ;
: GRAPH ( n -- )
  PAGE 1 GMODE GRID CURVE
  $CCCC GPATTERN  X DUP 0 SWAP 47 LINE  $FFFF GPATTERN
  0 0 AT-XY .RISE-SET ;

: MAIN
  PAGE DEGREE  -0.833E FSIN B! A
  S" LATITUDE? " ASK  FDUP FSIN B! S  FCOS B! K
  S" LONGITUDE? " ASK B! L
  S" TIME ZONE? " ASK B! Z
  ASK-DATE  DUP ONE-DAY  .RISE-SET CR .DAY
  KEY DROP GRAPH KEY DROP ;
