\ A full B-stack (16 numbers, the default --bstack) right below the return stack, which a
\ recursive word and CATCH use at the same time: neither overwrites the other.
\ expect text 0 "136 55"
: FILL16  17 1 DO I S>B LOOP ;
: SUM  15 0 DO B+ LOOP ;
: FIB  DUP 2 < IF EXIT THEN DUP 1- RECURSE SWAP 2 - RECURSE + ;
: WORK  FILL16 10 FIB SUM ;
: MAIN  PAGE ['] WORK CATCH DROP B. . ;
