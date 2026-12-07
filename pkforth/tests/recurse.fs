\ Recursion uses frames on the memory return stack; mutual recursion through DEFER.
\ expect text 0 "55 15 -1 0 -1"
\ expect text 1 "***"
\ expect text 2 "**"
\ expect text 3 "*"
\ expect text 4 "120 9"
: FIB DUP 2 < IF EXIT THEN DUP 1- RECURSE SWAP 2 - RECURSE + ;
: SUMTO DUP 0= IF EXIT THEN DUP >R 1- RECURSE R> + ;
DEFER ODD?
: EVEN? DUP 0= IF DROP TRUE EXIT THEN 1- ODD? ;
: (ODD?) DUP 0= IF DROP FALSE EXIT THEN 1- EVEN? ;
' (ODD?) IS ODD?
: TRI DUP 0= IF DROP EXIT THEN CR DUP 0 DO [CHAR] * EMIT LOOP 1- RECURSE ;
: F DUP 1 > IF DUP 1- RECURSE * THEN ;
: DEEP DUP 0= IF EXIT THEN 1- DUP >R RECURSE R> MAX ;
: MAIN 10 FIB . 5 SUMTO . 10 EVEN? . 7 EVEN? . 7 ODD? . 3 TRI CR 5 F . 10 DEEP . ;
