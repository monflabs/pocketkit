\ bcd.fs - --float bcd on the PC-G850VS: the form of its BASIC's numbers, for lib/float/bcd.fs,
\ and its string functions on numbers.
\ A number: byte 0 the exponent's hundreds and tens, byte 1 its units (high nibble) and the
\ sign (8 = negative), bytes 2-7 twelve digits, the first not 0 (all 0 for zero); the
\ exponent e (the number is d.ddd... * 10^e) is e, or 1000 + e when it is negative.

\ the number in (FB): its exponent, sign and digits
CREATE (FB) 8 ALLOT
: (FB.E) ( -- e ) (FB) C@ DUP 4 RSHIFT 100 * SWAP 15 AND 10 * + (FB) 1+ C@ 4 RSHIFT +
  DUP 500 > IF 1000 - THEN ;
: (FB.NEG) ( -- flag ) (FB) 1+ C@ 8 AND 0<> ;
: (FB.D) ( i -- digit ) DUP 2/ (FB) 2 + + C@ SWAP 1 AND IF 15 AND ELSE 4 RSHIFT THEN ;

: (FB.E!) ( e flag -- ) \ the exponent and the sign
  >R DUP 0< IF 1000 + THEN
  100 /MOD 4 LSHIFT SWAP 10 /MOD ROT OR (FB) C!
  4 LSHIFT R> IF 8 OR THEN (FB) 1+ C! ;

\ BASIC's string functions on numbers (the others are in lib/targets/g850/prelude.fs)
: VAL ( c-addr u -- ) ( F: -- r ) (STR>B) ;
: STR$ ( -- c-addr u ) ( F: r -- ) (B>STR) (S$KEEP) ;
: HEX$ ( -- c-addr u ) ( F: r -- ) (HEX$) (S$KEEP) ;
: DMS$ ( -- c-addr u ) ( F: r -- ) (DMS$) (S$KEEP) ;
