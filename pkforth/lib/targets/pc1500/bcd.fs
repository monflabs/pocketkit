\ bcd.fs - --float bcd on the PC-1500: the form of its BASIC's numbers, for lib/float/bcd.fs,
\ its string functions on numbers, and FMOD. It is compiled before lib/float/bcd.fs: FNIP, FLOAT+
\ and the others that this file redefines are still the prelude's here.
\ A number: byte 0 the exponent e (the number is d.ddd... * 10^e), a signed byte; byte 1 the
\ sign, 80h = negative; bytes 2-7 twelve digits, the first not 0 (all 0 for zero).

CREATE (FB) 8 ALLOT
: (FB.E) ( -- e ) (FB) C@ DUP 127 > IF 256 - THEN ;
: (FB.NEG) ( -- flag ) (FB) 1+ C@ 0<> ;
: (FB.D) ( i -- digit ) DUP 2/ (FB) 2 + + C@ SWAP 1 AND IF 15 AND ELSE 4 RSHIFT THEN ;
: (FB.E!) ( e flag -- ) $80 AND (FB) 1+ C! (FB) C! ;

\ BASIC's string functions on numbers. STR$ gives the text in BASIC's string buffer: it is
\ there until the next STR$.
: VAL ( c-addr u -- ) ( F: -- r ) (STR>B) ;
: STR$ ( -- c-addr u ) ( F: r -- ) (B>STR) ;

CREATE (FX) 8 ALLOT
\ In Forth, as this ROM has no routine for it (the others are in bcdfn.fs).
\ FMOD: the sign is that of r1, as the PC-G850VS's MOD
: FMOD ( F: r1 r2 -- r3 ) FABS (FX) F! FDUP F0< FABS
  FDUP (FX) F@ F/ FLOOR (FX) F@ F* F-  FDUP F0< IF (FX) F@ F+ THEN  IF FNEGATE THEN ;
