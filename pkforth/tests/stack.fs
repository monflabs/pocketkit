\ Stack words.
\ expect text 0 "2 1 1 2 1 3 2"
\ expect text 1 "1 2 1 2 1 3 2 2 1 2"
\ expect text 2 "2 1 4 3 2 1 2 1 0 5 5 1"
\ expect text 3 "0 3"
: L0 1 2 . . 1 2 SWAP . . 1 2 3 ROT . . . ;
: L1 CR 1 2 OVER . . . 1 2 3 -ROT . . . 1 2 NIP . 1 2 TUCK . . . ;
: L2 CR 1 2 3 4 2SWAP . . . . 1 2 2DUP . . . . 0 ?DUP . 5 ?DUP . . 1 2 3 2 PICK . 2DROP DROP ;
: L3 CR DEPTH . 1 2 3 DEPTH . DROP 2DROP ;
: MAIN L0 L1 L2 L3 ;
