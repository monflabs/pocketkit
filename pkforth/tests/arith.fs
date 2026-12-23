\ Single-cell arithmetic; / and MOD round toward zero like Forth850.
\ expect text 0 "7 -1 12 3 1 -3 -1 3"
\ expect text 1 "-7 7 5 -5 2 -2 100 33"
\ expect text 2 "4 5 -32768 -1 4 0 18"
\ expect cells=24,32 text 2 "4 5 32768 -1 4 0 18"
\ expect text 3 "16 -4 2 5 10 6 -3 1"
\ expect text 4 "0 -3 -14 0 7 1"
: L1 3 4 + . 3 4 - . 3 4 * . 7 2 / . 7 2 MOD . -7 2 / . -7 2 MOD . 7 -2 / NEGATE . ;
: L2 CR -7 ABS NEGATE . 7 ABS . 3 5 MAX . -5 3 MIN . 1 1+ . -1 1- . 1000 10 / . 100 3 / . ;
: L3 CR 2 2* . 11 2/ . 32767 1+ . 0 1- . 5 4 AND . 5 2 AND . 16 2 + . ;
: L4 CR 1 4 LSHIFT . -8 2/ . 16 3 RSHIFT . 6 4 2/ MAX 2 - 1+ . 2 3 + 2* . 3 2 * . -9 3 / . 7 3 /MOD DROP . ;
: L5 CR 5 3 XOR 3 = 1 AND . 7 -2 /MOD NIP . 100 7 -50 */ . 7 -3 MOD 2 * 1- 1- . 17 10 - . -1 -1 * . ;
: MAIN L1 L2 L3 L4 L5 ;
