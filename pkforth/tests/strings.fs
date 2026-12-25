\ Strings and character output.
\ expect text 0 "ABC  XYZ 3 A Z"
\ expect text 1 "HELLO, WORLD"
\ expect text 2 "*****"
\ expect text 3 "  42   -7 FF 1010"
\ expect text 4 "ABC5"
: L0 S" ABC" TYPE SPACE SPACE ." XYZ " S" ABC" NIP . 'A' EMIT SPACE [CHAR] Z EMIT ;
: L1 CR C" HELLO, WORLD" COUNT TYPE ;
: L2 CR 5 0 DO 42 EMIT LOOP ;
: L3 CR 42 4 .R -7 5 .R SPACE HEX 255 U. 2 BASE ! 10 . DECIMAL ;
\ TYPE of a string that 2R> leaves in DE and BC (a copy, as the PC-G850VS's STR$ makes one): the
\ code generator once swapped the address and the length there
CREATE BUF 8 ALLOT
: KEEP ( c-addr u -- c-addr' u ) DUP DROP BUF SWAP 2DUP 2>R MOVE 2R> ;
: L4 CR 5 S" ABC" KEEP TYPE . ;
: MAIN L0 L1 L2 L3 L4 ;
