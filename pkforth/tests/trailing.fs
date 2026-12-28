\ Words with a WHILE loop that are called, not copied: how deep the loop's body reaches in the stack
\ decides where the Z80 keeps the return address (src/analyze/stackfx.c). SEARCH and COMPARE too.
\ expect text 0 "2 0 0 3 14"
\ expect text 1 "-1 26 -1 17 0 26 -1 26"
\ expect text 2 "0 1 -1 -1 1 1 -1 0"
: S1 S" abcdefghijklmnopqrstuvwxyz" ;
: S2 S" abc" ; : S0 S" " ;
: DOWN ( a n -- a n' ) BEGIN DUP WHILE 2DUP + 1- C@ 3 AND WHILE 1- REPEAT THEN ;
: MAIN
  S" ab  " -TRAILING NIP . S"   " -TRAILING NIP . S0 -TRAILING NIP . S" a b" -TRAILING NIP .
  S1 DOWN NIP S1 1- DOWN NIP + S2 DOWN NIP + 34 - . CR
  S1 S2 SEARCH . . DROP S1 S" jkl" SEARCH . . DROP S1 S" mnoq" SEARCH . . DROP S1 S0 SEARCH . . DROP CR
  S1 S1 COMPARE . S1 S2 COMPARE . S2 S1 COMPARE . S0 S1 COMPARE . S1 S0 COMPARE .
  S" abd" S2 COMPARE . S" abb" S2 COMPARE . S0 S0 COMPARE . ;
