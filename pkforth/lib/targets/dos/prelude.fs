\ prelude.fs - machine words of a DOS program that are written in Forth (--target dos only).
\ Compiled after lib/prelude.fs; a word ends up in the output only if the program uses it.

\ KEY ( -- char ): wait for a key, with DOS's cursor; an arrow or a function key is 256 or more
: KEY GETKEY ;

\ ACCEPT ( c-addr +n1 -- +n2 ): a line typed on the keyboard; BS erases
: ACCEPT
  >R 0
  BEGIN
    KEY DUP 13 <>
  WHILE
    CASE
      8 OF DUP IF 1- 8 EMIT SPACE 8 EMIT THEN ENDOF
      DUP BL 127 WITHIN 2 PICK R@ U< AND IF DUP EMIT >R 2DUP + R@ SWAP C! 1+ R> THEN
    ENDCASE
  REPEAT DROP R> DROP NIP ;
