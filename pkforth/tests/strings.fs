\ Strings and character output.
\ expect text 0 "ABC  XYZ 3 A Z"
\ expect text 1 "HELLO, WORLD"
\ expect text 2 "*****"
\ expect text 3 "  42   -7 FF 1010"
: L0 S" ABC" TYPE SPACE SPACE ." XYZ " S" ABC" NIP . 'A' EMIT SPACE [CHAR] Z EMIT ;
: L1 CR C" HELLO, WORLD" COUNT TYPE ;
: L2 CR 5 0 DO 42 EMIT LOOP ;
: L3 CR 42 4 .R -7 5 .R SPACE HEX 255 U. 2 BASE ! 10 . DECIMAL ;
: MAIN L0 L1 L2 L3 ;
