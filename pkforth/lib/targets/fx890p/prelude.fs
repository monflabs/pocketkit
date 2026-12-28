\ prelude.fs - machine words of Casio's Z-1 family (FX-890P, Z-1, Z-1GR) that are written in Forth
\ and assembly (--target fx890p and z1gr only). Compiled after lib/prelude.fs; a word ends up in
\ the output only if the program uses it. They call the ROM's routines: INT 41h, AH = the function.

\ ---- keyboard

\ KEY ( -- char ): wait for a key, with a blinking cursor
: KEY
  CODE ( -- char )
        dec     si
        dec     si
        mov     [si],bx
        push    si
        push    bp
        mov     ah,3
        int     41h
        pop     bp
        pop     si
        mov     bl,dl
        mov     bh,0
  END-CODE ;

\ ACCEPT ( c-addr +n1 -- +n2 ): a line typed on the keyboard; BS erases, CLS starts again
: ACCEPT
  >R 0
  BEGIN
    KEY DUP 13 <>
  WHILE
    CASE
      8 OF DUP IF 1- 8 EMIT THEN ENDOF
      12 OF BEGIN DUP WHILE 1- 8 EMIT REPEAT ENDOF
      DUP BL 127 WITHIN 2 PICK R@ U< AND IF DUP EMIT >R 2DUP + R@ SWAP C! 1+ R> THEN
    ENDCASE
  REPEAT DROP R> DROP NIP ;

\ ---- graphics, with the ROM's routines: x 0-191, y 0-63 (y down; the display shows the 32 lines
\ of the rows around the cursor, 0-31 after PAGE). A figure with a point outside is not drawn.

0 VALUE (GMODE)                 \ the ROM's: 0 set the dots, 1 clear them, 2 invert them
\ GMODE ( n -- ): 0 clear the dots, 1 set them (the default), 2 or more invert them (XOR)
: GMODE DUP 2 U< IF 1 XOR ELSE DROP 2 THEN TO (GMODE) ;

: (GIN) ( x y -- xy flag ) 2DUP 64 U< SWAP 192 U< AND >R 256 * + R> ;
: (GFIG) ( xy1 xy2 mode function -- )        \ the ROM's line (13h), box (14h) and circle (15h)
  CODE ( xy1 xy2 mode function -- )
        mov     ah,bl
        mov     dx,[si]
        mov     cx,[si+2]
        mov     bx,[si+4]
        add     si,6
        push    si
        push    bp
        int     41h
        pop     bp
        pop     si
        lodsw
        mov     bx,ax
  END-CODE ;
: (G2) ( x1 y1 x2 y2 -- xy1 xy2 flag ) (GIN) >R -ROT (GIN) R> AND >R SWAP R> ;
: (GLN) ( x1 y1 x2 y2 mode -- ) >R (G2) IF R> $13 (GFIG) ELSE 2DROP R> DROP THEN ;
\ a dot is a line to itself, which the ROM draws twice: nothing when it inverts
: PSET ( x y -- ) (GMODE) 2 = IF 2DUP POINT ABS ELSE (GMODE) THEN >R 2DUP R> (GLN) ;
: LINE ( x1 y1 x2 y2 -- ) 2OVER 2OVER D= IF 2DROP PSET ELSE (GMODE) (GLN) THEN ;
: PRESET ( x y -- ) 2DUP 1 (GLN) ;
\ the corners in order: the left and top one first
: (ORD) ( x1 y1 x2 y2 -- x3 y3 x4 y4 )
  ROT 2DUP MIN >R MAX >R 2DUP MIN -ROT MAX R> R> SWAP >R SWAP R> ;
: BOX ( x1 y1 x2 y2 -- )
  (ORD) 2OVER 2OVER ROT = >R = R> OR IF LINE EXIT THEN  \ a line, which the ROM's box refuses
  (G2) IF (GMODE) $14 (GFIG) ELSE 2DROP THEN ;
: BOXF ( x1 y1 x2 y2 -- ) (ORD) ROT >R 1+ R> ?DO 2DUP I SWAP I LINE LOOP 2DROP ;
: CIRCLE ( x y r -- )
  >R (GIN) R@ 1 192 WITHIN AND IF R> (GMODE) $15 (GFIG) ELSE DROP R> DROP THEN ;

\ ---- time

\ TICKS ( -- u ): a clock that counts tenths of a second
: TICKS $16F2 @ ;
\ MS ( u -- ): wait at least u milliseconds, to a tenth of a second
: MS 0 100 UM/MOD NIP 2 + TICKS BEGIN 2DUP TICKS SWAP - U> WHILE REPEAT 2DROP ;
