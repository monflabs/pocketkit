\ A number from 1 to 100 to find.

CREATE LINE 10 ALLOT
VARIABLE SEED

: INPUT# ( -- u flag )                  \ a line; the flag is false if it is not a number
  LINE DUP 10 ACCEPT                    ( addr u )
  DUP 0= IF NIP DUP EXIT THEN
  0 0 2SWAP >NUMBER NIP 0=              ( ud flag )
  NIP ;

: RANDOM ( n -- 0..n-1 )
  SEED @ 31421 * 6927 + 65535 AND DUP SEED !
  7 RSHIFT SWAP MOD ;

: RANDOMIZE ( -- )                      \ count until a key is pressed
  0 BEGIN 1+ KEY? UNTIL  SEED !  KEY DROP ;

: PLAY ( secret -- )
  0 BEGIN                               ( secret tries )
    1+  CR ." Your guess? " INPUT# IF   ( secret tries guess )
      2 PICK 2DUP < IF ."  - too small" THEN
      2DUP > IF ."  - too large" THEN  =
    ELSE DROP ."  - a number, please" FALSE THEN
  UNTIL
  CR ." Found, in " . ." tries" CR DROP ;

: MAIN ( -- )
  ." I think of a number from 1 to 100." CR
  ." Press a key when you are ready." RANDOMIZE
  100 RANDOM 1+ PLAY ;
