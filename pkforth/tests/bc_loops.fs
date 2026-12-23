\ Loops whose index stays in BC although their body uses ?DUP, LSHIFT, RSHIFT, a
\ multiplication by a variable (rt_mul between push bc and pop bc), WITHIN, 2@, 2!
\ and 2OVER. The sums are computed in Python.
\ expect text 0 "-20532 16664 -6487"
\ expect cells=24 text 0 "-6246452 82200 59049"
\ expect cells=32 text 0 "10530764 82200 59049"

VARIABLE V  2VARIABLE D2  VARIABLE M
: L1 ( -- n )  0  300 0 DO
     I 3 AND ?DUP IF + THEN
     I DUP 7 AND LSHIFT +  I DUP 3 AND RSHIFT +  I DUP 3 + * +
     I 100 200 WITHIN +  LOOP ;
: L2 ( -- n )  0  200 0 DO  I I 1+ D2 2!  D2 2@ 5 6 2OVER + + + + + +  LOOP ;
: L3 ( -- n )  3 M !  1  10 0 DO  M @ *  LOOP ;
: MAIN  L1 . L2 . L3 . CR ;
