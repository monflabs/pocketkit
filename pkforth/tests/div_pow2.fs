\ n / 2^k, n MOD 2^k and n 2^k /MOD take a fast path for k = 1..8 (no rt_sdiv).
\ n is checked against the generic division, whose divisor is in a variable: -1100..1100, every
\ 97th value of the 16-bit range, and the extremes (all 65536 values once passed, but take too
\ long on rt850).
\ expect text 0 "OK"

VARIABLE BAD  VARIABLE DV

: SAME2 ( r1 q1 r2 q2 -- flag ) ROT = >R = R> AND ;
: BAD! ( flag -- ) 0= IF 1 BAD +! THEN ;
: T2 ( n -- ) 2 DV !  DUP 2 / OVER DV @ / = BAD!  DUP 2 MOD OVER DV @ MOD = BAD!
   DUP 2 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T4 ( n -- ) 4 DV !  DUP 4 / OVER DV @ / = BAD!  DUP 4 MOD OVER DV @ MOD = BAD!
   DUP 4 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T8 ( n -- ) 8 DV !  DUP 8 / OVER DV @ / = BAD!  DUP 8 MOD OVER DV @ MOD = BAD!
   DUP 8 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T16 ( n -- ) 16 DV !  DUP 16 / OVER DV @ / = BAD!  DUP 16 MOD OVER DV @ MOD = BAD!
   DUP 16 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T32 ( n -- ) 32 DV !  DUP 32 / OVER DV @ / = BAD!  DUP 32 MOD OVER DV @ MOD = BAD!
   DUP 32 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T64 ( n -- ) 64 DV !  DUP 64 / OVER DV @ / = BAD!  DUP 64 MOD OVER DV @ MOD = BAD!
   DUP 64 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T128 ( n -- ) 128 DV !  DUP 128 / OVER DV @ / = BAD!  DUP 128 MOD OVER DV @ MOD = BAD!
   DUP 128 /MOD ROT DV @ /MOD SAME2 BAD! ;
: T256 ( n -- ) 256 DV !  DUP 256 / OVER DV @ / = BAD!  DUP 256 MOD OVER DV @ MOD = BAD!
   DUP 256 /MOD ROT DV @ /MOD SAME2 BAD! ;
: ALL ( n -- ) DUP T2 DUP T4 DUP T8 DUP T16 DUP T32 DUP T64 DUP T128 DUP T256 DROP ;
: MAIN  0 BAD !  1100 -1100 DO I ALL LOOP  676 0 DO I 97 * -32768 + ALL LOOP
   -32768 ALL  32767 ALL  -32767 ALL
   BAD @ IF ." BAD " BAD @ U. ELSE ." OK" THEN CR ;
