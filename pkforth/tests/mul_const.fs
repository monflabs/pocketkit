\ n * c with a constant c takes shifts and adds instead of rt_mul when c has few bits set,
\ and / MOD /MOD by a power of two keep a loop's index in BC. Each result is checked against
\ the generic word, whose constant is in a variable, inside DO loops whose index is in BC.
\ expect text 0 "OK 30968"
\ expect cells=24,32 text 0 "OK 7371000"

VARIABLE BAD  VARIABLE CV  VARIABLE SUM
: BAD! ( flag -- ) 0= IF 1 BAD +! THEN ;
: M3 ( n -- ) 3 CV !  DUP 3 * SWAP CV @ * = BAD! ;
: M5 ( n -- ) 5 CV !  DUP 5 * SWAP CV @ * = BAD! ;
: M6 ( n -- ) 6 CV !  DUP 6 * SWAP CV @ * = BAD! ;
: M7 ( n -- ) 7 CV !  DUP 7 * SWAP CV @ * = BAD! ;
: M10 ( n -- ) 10 CV !  DUP 10 * SWAP CV @ * = BAD! ;
: M12 ( n -- ) 12 CV !  DUP 12 * SWAP CV @ * = BAD! ;
: M24 ( n -- ) 24 CV !  DUP 24 * SWAP CV @ * = BAD! ;
: M40 ( n -- ) 40 CV !  DUP 40 * SWAP CV @ * = BAD! ;
: M64 ( n -- ) 64 CV !  DUP 64 * SWAP CV @ * = BAD! ;
: M100 ( n -- ) 100 CV !  DUP 100 * SWAP CV @ * = BAD! ;
: M128 ( n -- ) 128 CV !  DUP 128 * SWAP CV @ * = BAD! ;
: M146 ( n -- ) 146 CV !  DUP 146 * SWAP CV @ * = BAD! ;
: M255 ( n -- ) 255 CV !  DUP 255 * SWAP CV @ * = BAD! ;
: M320 ( n -- ) 320 CV !  DUP 320 * SWAP CV @ * = BAD! ;
: M512 ( n -- ) 512 CV !  DUP 512 * SWAP CV @ * = BAD! ;
: M1000 ( n -- ) 1000 CV !  DUP 1000 * SWAP CV @ * = BAD! ;
: M1536 ( n -- ) 1536 CV !  DUP 1536 * SWAP CV @ * = BAD! ;
: MM8 ( n -- ) -8 CV !  DUP -8 * SWAP CV @ * = BAD! ;
: ALL ( n -- ) DUP M3 DUP M5 DUP M6 DUP M7 DUP M10 DUP M12 DUP M24 DUP M40 DUP M64 DUP M100 DUP M128 DUP M146 DUP M255 DUP M320 DUP M512 DUP M1000 DUP M1536 DUP MM8 DROP ;
\ a loop whose body multiplies and divides by constants: the index, in BC, must survive (the
\ sum is computed in Python)
: L1 ( -- )  0 SUM !  1000 0 DO I 24 * I 10 * - I 4 / + I 8 MOD + I 2 /MOD + + SUM +! LOOP ;
: MAIN  0 BAD !  1100 -1100 DO I ALL LOOP  676 0 DO I 97 * -32768 + ALL LOOP
   -32768 ALL  32767 ALL
   L1
   BAD @ IF ." BAD " BAD @ U. ELSE ." OK" THEN  SPACE SUM @ . CR ;
