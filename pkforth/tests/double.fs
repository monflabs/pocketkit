\ Double-cell words and mixed arithmetic.
\ expect text 0 "100000 -100000 70000 3"
\ expect text 1 "-1 0 -1 1000000 2 1 -1"
\ expect text 2 "65535 0 33 1 -3 1"
\ expect cells=24 text 2 "16777215 0 33 1 -3 1"
\ expect cells=32 text 2 "4294967295 0 33 1 -3 1"
\ machine only: L2 runs UM/MOD on two cells, the third one is what the stack holds below
: L0 100000. D. -100000. D. 50000. 20000. D+ D. 10. 7. D- D>S . ;
: L1 CR -1. D0< . 1. D0= . 1. 1. D= . 1000 1000 M* D. 7 0 3 UM/MOD . . -7. 2 FM/MOD NIP 3 + . ;
: L2 CR 65535 0 UM/MOD NIP U. 0 . 100 3 / . 100 3 MOD . -10 3 / . 3 1 MAX 2 MIN 1- . ;
: MAIN L0 L1 L2 ;
