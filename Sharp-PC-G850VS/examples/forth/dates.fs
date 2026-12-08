\ DATES: a date calculator for the Gregorian calendar.
\ Type a date as YYYY/MM/DD: it gives the day of the week, the day of the year and the ISO 8601
\ week number, and the number of days from the date typed before it. Type a year alone for the
\ date of Easter. An empty line ends the program.
\ Shows: integer and double-cell arithmetic (a day count passes 65535), >NUMBER to read the
\ fields, pictured numeric output for leading zeros, a string table.
\
\ The test types 2026/12/08, 2027/01/01 (in ISO week 53 of 2026), 2027 and an empty line.
\ setup keys 2D 24 2D 36 3F 2C 2D 3F 24 3D 28 2D 24 2D 3C 3F 24 2C 3F 24 2C 28 2D 24 2D 3C 28 28
\ expect text 0 "FRI  DAY 1  WEEK 53"
\ expect text 1 "+24 DAYS"
\ expect text 2 "?2027"
\ expect text 3 "EASTER 2027/03/28"
\ expect text 4 "?"

CREATE BUF 24 ALLOT
CREATE FIELD 3 CELLS ALLOT              \ the numbers typed: year, month, day
VARIABLE #FIELDS
2VARIABLE PREVIOUS                       \ the day number of the date typed before, or 0.

: 3DUP ( x1 x2 x3 -- x1 x2 x3 x1 x2 x3 )  2 PICK 2 PICK 2 PICK ;

: YEAR ( -- y )   FIELD @ ;
: MONTH ( -- m )  FIELD CELL+ @ ;
: DAY ( -- d )    FIELD 2 CELLS + @ ;

: LEAP? ( y -- flag )
  DUP 4 MOD 0=  OVER 100 MOD 0<> AND  SWAP 400 MOD 0= OR ;

CREATE MONTH-LENGTHS  31 C, 28 C, 31 C, 30 C, 31 C, 30 C, 31 C, 31 C, 30 C, 31 C, 30 C, 31 C,
: DAYS-IN ( y m -- n )
  DUP 2 = IF DROP LEAP? IF 29 ELSE 28 THEN EXIT THEN
  NIP 1- MONTH-LENGTHS + C@ ;

\ The number of days from a fixed origin to y/m/d. The year starts in March, so that February,
\ and its leap day, comes last: the days before month m are then (153 (m-3) + 2) / 5.
: DAY-NUMBER ( y m d -- d )
  >R  DUP 3 < IF 12 + SWAP 1- SWAP THEN
  3 - 153 * 2 + 5 /  R> +
  OVER 4 /  + OVER 100 / -  OVER 400 / +
  SWAP 365 M*  ROT S>D D+ ;

\ d mod 7, for a positive double whose quotient by 7 does not fit in a cell
: D7MOD ( d -- n )  0 7 UM/MOD DROP  7 UM/MOD DROP ;

\ 1 for Monday to 7 for Sunday (ISO 8601). Day number 0 mod 7 is a Tuesday.
: WEEKDAY ( d -- n )  1. D+ D7MOD 1+ ;

: DAY-OF-YEAR ( y m d -- n )
  2 PICK 1 1 DAY-NUMBER >R >R  DAY-NUMBER R> R>  D-  DROP 1+ ;

\ ISO weeks start on Monday; week 1 is the one with the year's first Thursday. A year has 53
\ weeks if it starts on a Thursday, or on a Wednesday in a leap year.
: WEEKS-IN ( y -- n )
  DUP 1 1 DAY-NUMBER WEEKDAY
  DUP 4 = SWAP 3 = ROT LEAP? AND OR IF 53 ELSE 52 THEN ;

: ISO-WEEK ( y m d -- n )
  2 PICK >R
  3DUP DAY-OF-YEAR >R  DAY-NUMBER WEEKDAY  R> SWAP - 10 + 7 /
  DUP 0= IF DROP R> 1- WEEKS-IN EXIT THEN
  DUP R> WEEKS-IN > IF DROP 1 THEN ;

\ Easter Sunday, by the anonymous Gregorian algorithm (Meeus/Jones/Butcher)
VARIABLE A  VARIABLE B  VARIABLE C  VARIABLE H  VARIABLE L
: EASTER ( y -- m d )
  DUP 19 MOD A !  100 /MOD B ! C !
  A @ 19 *  B @ +  B @ 4 / -  B @ 8 + 25 / B @ SWAP - 1+ 3 / -  15 +  30 MOD H !
  32  B @ 4 MOD 2* +  C @ 4 / 2* +  H @ -  C @ 4 MOD -  7 MOD L !
  H @ L @ +  A @ 11 H @ * + 22 L @ * + 451 / 7 * -  114 +
  31 /MOD SWAP 1+ ;

CREATE DAY-NAMES  S" MONTUEWEDTHUFRISATSUN" HERE OVER ALLOT SWAP MOVE
: .WEEKDAY ( n -- )  1- 3 * DAY-NAMES + 3 TYPE ;
: .2 ( n -- )  0 <# # # #> TYPE ;
: .DATE ( y m d -- )  ROT 0 .R  ." /" SWAP .2 ." /" .2 ;

\ Read up to 3 numbers from the line, skipping what is between them
: DIGIT? ( c-addr u -- flag )  IF C@ '0' - 10 U< ELSE DROP FALSE THEN ;
: SKIP ( c-addr u -- c-addr' u' )
  BEGIN DUP IF 2DUP DIGIT? 0= ELSE FALSE THEN WHILE 1 /STRING REPEAT ;
: READ-FIELDS ( c-addr u -- )
  0 #FIELDS !
  BEGIN SKIP DUP #FIELDS @ 3 < AND WHILE
    0 0 2SWAP >NUMBER 2SWAP D>S  #FIELDS @ CELLS FIELD + !  1 #FIELDS +!
  REPEAT 2DROP ;

: VALID? ( -- flag )
  MONTH 1 13 WITHIN  IF DAY 1 YEAR MONTH DAYS-IN 1+ WITHIN ELSE FALSE THEN
  YEAR 1583 10000 WITHIN AND ;

: SHOW-DATE
  VALID? 0= IF ." NOT A DATE" CR EXIT THEN
  YEAR MONTH DAY DAY-NUMBER  2DUP WEEKDAY .WEEKDAY
  ."   DAY " YEAR MONTH DAY DAY-OF-YEAR 0 .R
  ."   WEEK " YEAR MONTH DAY ISO-WEEK 0 .R CR
  PREVIOUS 2@ D0= 0= IF
    2DUP PREVIOUS 2@ D-  2DUP D0< 0= IF ." +" THEN  0 D.R ."  DAYS" CR
  THEN
  PREVIOUS 2! ;

: SHOW-EASTER
  YEAR 1583 10000 WITHIN 0= IF ." NOT A YEAR" CR EXIT THEN
  ." EASTER " YEAR DUP EASTER .DATE CR ;

: MAIN
  PAGE ." DATES  YYYY/MM/DD  YYYY" CR
  0. PREVIOUS 2!
  BEGIN
    ." ?" BUF 20 ACCEPT CR
  DUP WHILE
    BUF SWAP READ-FIELDS
    #FIELDS @ CASE
      1 OF SHOW-EASTER ENDOF
      3 OF SHOW-DATE ENDOF
      ." YYYY/MM/DD OR YYYY" CR
    ENDCASE
  REPEAT DROP ;
