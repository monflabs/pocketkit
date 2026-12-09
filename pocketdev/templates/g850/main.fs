\ {{NAME}}: asks for a number and prints its square. Test: pocket test {{FILE}}
\ The lines below are its test: keys typed (12 RETURN), then what the screen must show.
\ setup keys 2C 2D 28
\ expect text 0 "N? 12"
\ expect text 1 "144"
CREATE BUF 8 ALLOT
: SQUARE ( n -- n*n )  DUP * ;
: READ-NUMBER ( -- n )  BUF 6 ACCEPT  BUF SWAP  0. 2SWAP >NUMBER 2DROP D>S ;
: MAIN  PAGE ." N? " READ-NUMBER CR SQUARE . ;
