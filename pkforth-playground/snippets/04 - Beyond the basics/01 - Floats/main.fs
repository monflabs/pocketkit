\ A number with an E is a float.

3.14159E FCONSTANT PI

: AREA ( r -- a )  FDUP F* PI F* ;

: SQRT ( r -- r' )                      \ Newton's method: average x and r / x
  FDUP                                  \ r x
  12 0 DO  FOVER FOVER F/ F+ 2E F/  LOOP
  FNIP ;

: CELSIUS ( f -- c )  32E F- 5E F* 9E F/ ;

: MAIN ( -- )
  5 SET-PRECISION
  ." Area of a circle of radius 2: " 2E AREA F. CR
  ." Square root of 2: " 2E SQRT F. CR
  ." 1 / 3 = " 1E 3E F/ F. CR
  ." 1E10 * 1E10 = " 1E10 FDUP F* F. CR
  ." 32, 122 and 212 F in C: "
  213 32 DO I S>F CELSIUS F. 90 +LOOP CR ;
