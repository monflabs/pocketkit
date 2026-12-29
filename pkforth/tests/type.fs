\ type.fs - TYPE with its operands wherever they are: constants, registers, memory, swapped, with
\ items under them, in loops that keep an index in a register, and of length 0
\ expect text 0 "ab:abc:cba:7 8 9"
\ expect text 1 "xyz:yz:z::1 2 3"
\ expect text 2 "0ab1ab2ab:5 4"
\ expect text 3 "a b ab :11 22"
CREATE ABC  BL C, 'a' C, 'b' C, 'c' C, 'b' C, 'a' C,
: BAR [CHAR] : EMIT ;
: T0 7 8 9  ABC 1+ 2 TYPE BAR  3 ABC 1+ SWAP TYPE BAR  ABC 3 + 3 TYPE BAR  ROT . SWAP . . ;
: T1 3 2 1  S" xyz" BEGIN 2DUP TYPE BAR 1 /STRING DUP 0= UNTIL TYPE BAR  . . . ;
: T2 5 4  3 0 DO I [CHAR] 0 + EMIT  S" ab" TYPE LOOP BAR  SWAP . . ;
: T3 11 22  3 0 DO ABC 1+ I 2 = IF 2 ELSE I + 1 THEN TYPE SPACE LOOP BAR  SWAP . . ;
: MAIN T0 CR T1 CR T2 CR T3 ;
