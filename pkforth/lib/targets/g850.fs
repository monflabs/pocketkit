\ g850.fs - machine words of the PC-G850V(S) that are written in Forth (--target g850 only).
\ Compiled after prelude.fs; a word ends up in the output only if the program uses it.
\ KEY, EDIT and ACCEPT follow Forth850 v1.4 (c) 2022 Robert van Engelen, BSD 3-Clause License.

\ ---- keyboard

\ KEY ( -- char ): wait for a key, with the character under the cursor in reverse video
: KEY 1 REVERSE GETKEY 1 REVERSE ;

\ ---- line editor: EDIT ( c-addr +n1 n2 n3 n4 -- c-addr +n5 ) edits the string of length n2
\ in the buffer c-addr of size +n1, cursor at n3, the first n4 characters not editable

0 VALUE (EDX)    0 VALUE (EDY)                     \ the screen position of the buffer
0 VALUE (EDBUF)  0 VALUE (EDMIN)  0 VALUE (EDCUR)  0 VALUE (EDLEN)  0 VALUE (EDMAX)

: (EDXY) ( -- x y ) (EDCUR) (EDX) + 24 /MOD (EDY) + ;
\ the buffer from the cursor to its end or the end of the screen
: (EDTYPE) (EDBUF) (EDCUR) + (EDXY) 2DUP AT-XY 24 * + 144 SWAP - (EDLEN) (EDCUR) - UMIN TYPE ;
\ the line of the buffer under the cursor
: (EDLINE) (EDXY) SWAP (EDLEN) (EDCUR) - + 24 UMIN SWAP 0 OVER AT-XY (EDY) - 24 * (EDX) -
  DUP 0< IF DROP (EDX) SPACES (EDX) - 0 THEN (EDBUF) + SWAP TYPE ;
: (EDINS) ( char -- )
  (EDLEN) (EDMAX) U< IF
    (EDBUF) (EDCUR) + DUP DUP 1+ (EDLEN) (EDCUR) - CMOVE> C!
    (EDLEN) 1+ TO (EDLEN) (EDTYPE) (EDCUR) 1+ TO (EDCUR) EXIT
  THEN DROP ;
: (EDDEL)
  (EDCUR) (EDMIN) U> IF
    (EDBUF) (EDCUR) + DUP 1- (EDLEN) (EDCUR) - CMOVE
    BL (EDBUF) (EDLEN) + 1- C! (EDCUR) 1- TO (EDCUR) (EDTYPE) (EDLEN) 1- TO (EDLEN)
  THEN ;
\ keep the cursor in the buffer and on the screen, scrolling when needed
: (EDUPD)
  (EDCUR) (EDLEN) MIN (EDMAX) 1- MIN (EDMIN) MAX TO (EDCUR)
  BEGIN
    (EDXY) SWAP X!
    DUP 0< IF DROP 0 Y! (EDY) 1+ TO (EDY) $1E EMIT
    ELSE DUP 6 < IF Y! EXIT THEN
      DROP 5 Y! (EDY) 1- TO (EDY) $1F EMIT
    THEN
    (EDLINE)
  AGAIN ;
: EDIT ( c-addr +n1 n2 n3 n4 -- c-addr +n5 )
  TO (EDMIN) TO (EDCUR) TO (EDLEN) TO (EDMAX) TO (EDBUF) X@ TO (EDX) Y@ TO (EDY)
  (EDCUR) 0 TO (EDCUR) (EDTYPE) TO (EDCUR)
  BEGIN
    (EDUPD) KEY
    CASE
      $0D OF (EDLEN) TO (EDCUR) (EDUPD) (EDBUF) (EDLEN) EXIT ENDOF
      $08 OF (EDDEL) ENDOF
      $0C OF (EDBUF) (EDLEN) (EDMIN) /STRING BLANK
             (EDMIN) TO (EDCUR) (EDUPD) (EDTYPE) (EDMIN) TO (EDLEN) ENDOF
      $1C OF (EDCUR) 1+ TO (EDCUR) ENDOF
      $1D OF (EDCUR) 1- TO (EDCUR) ENDOF
      $1E OF (EDCUR) 24 - TO (EDCUR) ENDOF
      $1F OF (EDCUR) 24 + TO (EDCUR) ENDOF
      DUP BL $7F WITHIN IF DUP (EDINS) THEN
    ENDCASE
  AGAIN ;
: ACCEPT ( c-addr +n1 -- +n2 ) 0 0 0 EDIT NIP ;

\ ---- graphics, through BASIC's graphics engine in ROM: x 0-143, y 0-47 (y down), clipped

1 VALUE (GMODE)  -1 VALUE (GPATTERN)
\ GMODE ( n -- ): 0 clear the dots, 1 set them (the default), 2 or more invert them (XOR)
: GMODE TO (GMODE) ;
\ GPATTERN ( u -- ): the dash pattern of LINE, BOX, BOXF and CIRCLE, bit 15 first; -1 = solid
: GPATTERN TO (GPATTERN) ;
: (GPEN) (GMODE) $777F C! (GPATTERN) $777D ! ;
: (GEND) ( x2 y2 -- ) $7969 ! $7967 ! (GPEN) ;
: PSET ( x y -- ) (GMODE) $777F C! -1 $777D ! (PSET) ;
: PRESET ( x y -- ) 0 $777F C! -1 $777D ! (PSET) ;
: LINE ( x1 y1 x2 y2 -- ) (GEND) (LINE) ;
: BOX ( x1 y1 x2 y2 -- ) (GEND) (BOX) ;
: BOXF ( x1 y1 x2 y2 -- ) (GEND) (BOXF) ;
: CIRCLE ( x y r -- ) (GPEN) (CIRCLE) ;
: PAINT ( x y n -- ) (PAINT) ;
\ GCURSOR ( x y -- ): where GPRINT draws (y = the lowest of the 8 dots)
: GCURSOR $79DD ! $79DB ! ;
: GPRINT ( c-addr u -- ) 0 $777F C! (GPRINT) ;

\ ---- files: the RAM disk's DAT files, with the Forth 2012 File-Access words. A fileid is the
\ ROM's file number, 2 or 3 (two files at most); an ior is 0 or the ROM's error code (the
\ BASIC error byte). Names are "NAME.EXT" (8 + 3 characters; no extension = .BAS, as BASIC).

1 CONSTANT R/O  2 CONSTANT W/O  3 CONSTANT A/O
: BIN ( fam -- fam ) ;
\ FILE-SIZE-NEW: the room, in bytes, of a file made by CREATE-FILE (DAT files do not grow)
1024 VALUE FILE-SIZE-NEW

CREATE (F83) 11 ALLOT                   \ the 11-byte directory form, for FOPEN
CREATE (FNAME) 16 ALLOT                 \ the BASIC form "NAME.EXT" + 0Dh, for FINIT and FILEKILL
: (FDOT) ( c-addr u -- n ) DUP 0 ?DO OVER I + C@ [CHAR] . = IF 2DROP I UNLOOP EXIT THEN LOOP NIP ;
: (FNAME83) ( c-addr u -- c-addr11 ior )
  (F83) 11 BL FILL  2DUP (FDOT) >R
  R@ 1 9 WITHIN 0= IF 2DROP R> DROP (F83) $10 EXIT THEN
  OVER (F83) R@ CMOVE  R@ - SWAP R> + SWAP
  DUP 0= IF 2DROP S" .BAS" THEN
  1 /STRING DUP 3 > IF 2DROP (F83) $10 EXIT THEN
  (F83) 8 + SWAP CMOVE (F83) 0 ;
: (FBASIC) ( c-addr11 -- c-addr )
  [CHAR] " (FNAME) C!  DUP 8 -TRAILING DUP >R (FNAME) 1+ SWAP CMOVE
  (FNAME) 1+ R> +  [CHAR] . OVER C! 1+
  SWAP 8 + 3 -TRAILING >R OVER R@ CMOVE R> +
  [CHAR] " OVER C! 1+ $0D SWAP C! (FNAME) ;
: (FFREE) ( -- fileid | 0 ) $78E5 C@ DUP $40 AND 0= IF DROP 2 EXIT THEN $80 AND 0= 3 AND ;

: DELETE-FILE ( c-addr u -- ior ) (FNAME83) ?DUP IF NIP EXIT THEN (FBASIC) (FKILL) ;
: OPEN-FILE ( c-addr u fam -- fileid ior )
  >R (FNAME83) ?DUP IF R> DROP NIP 0 SWAP EXIT THEN
  (FFREE) DUP 0= IF 2DROP R> DROP 0 $86 EXIT THEN
  TUCK R> (FOPEN) ;
: CREATE-FILE ( c-addr u fam -- fileid ior )
  >R 2DUP DELETE-FILE DROP
  2DUP (FNAME83) ?DUP IF R> DROP NIP NIP NIP 0 SWAP EXIT THEN
  (FBASIC) FILE-SIZE-NEW 1+ (FINIT) ?DUP IF R> DROP NIP NIP 0 SWAP EXIT THEN
  R> OPEN-FILE ;

0 VALUE (FID)  0 VALUE (FBUF)  0 VALUE (FN)
: READ-FILE ( c-addr u1 fileid -- u2 ior )
  TO (FID) SWAP TO (FBUF) 0 TO (FN)
  BEGIN (FN) OVER < WHILE
    (FID) (FGETC) ?DUP IF NIP NIP (FN) SWAP EXIT THEN
    DUP 0< IF 2DROP (FN) 0 EXIT THEN
    (FBUF) (FN) + C! (FN) 1+ TO (FN)
  REPEAT DROP (FN) 0 ;
\ READ-LINE: a line ends with LF (0Ah); CR (0Dh) is dropped
: READ-LINE ( c-addr u1 fileid -- u2 flag ior )
  TO (FID) SWAP TO (FBUF) 0 TO (FN)
  BEGIN (FN) OVER < WHILE
    (FID) (FGETC) ?DUP IF NIP NIP (FN) FALSE ROT EXIT THEN
    DUP 0< IF 2DROP (FN) DUP 0<> 0 EXIT THEN
    DUP $0A = IF 2DROP (FN) TRUE 0 EXIT THEN
    DUP $0D = IF DROP ELSE (FBUF) (FN) + C! (FN) 1+ TO (FN) THEN
  REPEAT DROP (FN) TRUE 0 ;
: WRITE-FILE ( c-addr u fileid -- ior )
  TO (FID) 0 ?DO DUP I + C@ (FID) (FPUTC) ?DUP IF NIP UNLOOP EXIT THEN LOOP DROP 0 ;
\ WRITE-LINE: the line, then CR LF
: WRITE-LINE ( c-addr u fileid -- ior )
  DUP >R WRITE-FILE ?DUP IF R> DROP EXIT THEN
  $0D R@ (FPUTC) ?DUP IF R> DROP EXIT THEN $0A R> (FPUTC) ;

\ ---- serial port (the USART) and printer; iors as for files (-28 = BREAK for the serial words)

\ SIO-BAUD ( n -- ): 300 600 1200 2400 4800 or 9600 bits/s (else THROW -24), for SIO-OPEN
: SIO-BAUD  DUP 300 / TUCK 300 * <> OVER DUP 1- AND OR OVER 1 33 WITHIN 0= OR
  IF -24 THROW THEN $78ED C! ;
\ SIO-TYPE ( c-addr u -- ior )
: SIO-TYPE  0 ?DO DUP I + C@ SIO-EMIT ?DUP IF NIP UNLOOP EXIT THEN LOOP DROP 0 ;
\ PRT-TYPE ( c-addr u -- ior )
: PRT-TYPE  0 ?DO DUP I + C@ PRT-EMIT ?DUP IF NIP UNLOOP EXIT THEN LOOP DROP 0 ;

\ ---- BASIC's string functions, on Forth strings ( c-addr u ). LEFT$ RIGHT$ MID$ give a part
\ of the string itself; CHR$ gives a character of a 256-byte table; S+ (BASIC's +), STR$, HEX$,
\ DMS$ and INKEY$ give their result in a ring of 1024 bytes. Arguments outside BASIC's range THROW -11 (its error
\ 33h), a result longer than 255 characters THROW -1085 (55h).

: (B255) ( n -- n ) DUP 255 U> IF -11 THROW THEN ;
: LEN ( c-addr u -- u ) NIP ;
: LEFT$ ( c-addr u n -- c-addr u' ) (B255) MIN ;
: RIGHT$ ( c-addr u n -- c-addr' u' ) (B255) OVER MIN TUCK - ROT + SWAP ;
\ MID$ ( c-addr u n m -- c-addr' u' ): m characters from the n-th (1 to 255)
: MID$  (B255) SWAP (B255) DUP 0= IF -11 THROW THEN
  1- ROT OVER - 0 MAX ROT MIN >R + R> ;
: ASC ( c-addr u -- char ) IF C@ ELSE DROP 0 THEN ;
\ VAL: STR>B under its BASIC name
: VAL ( c-addr u -- ) ( B: -- r ) STR>B ;

CREATE (CHR$)  : (CHR$,) 256 0 DO I C, LOOP ; (CHR$,)
\ CHR$ ( char -- c-addr u ): u = 1, or 0 for CHR$ 0 (BASIC's CHR$ 0 is the empty string)
: CHR$  (B255) DUP (CHR$) + SWAP 0<> 1 AND ;

\ S+ ( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 ): the two strings joined, in a ring of 1024 bytes.
\ A result stays valid while the S+ results made after it total less than 512 characters.
\ When string 1 is the last result, string 2 is appended to it in place, as BASIC does.
CREATE (S$) 1024 ALLOT
0 VALUE (S$P)                                      \ the next free byte (offset)
0 VALUE (S$L)                                      \ the last result (offset)
0 VALUE (S$D)
: (S$ALLOT) ( n -- c-addr )
  (S$P) OVER + 1024 > IF 0 TO (S$P) THEN (S$P) DUP TO (S$L) + TO (S$P) (S$) (S$L) + ;
: S+  2 PICK OVER + DUP 255 U> IF -1085 THROW THEN >R
  3 PICK (S$) (S$L) + =  2 PICK (S$L) + (S$P) = AND  (S$L) R@ + 1025 < AND IF
    (S$) (S$P) + SWAP DUP (S$P) + TO (S$P) MOVE  R> NIP EXIT THEN
  R@ (S$ALLOT) TO (S$D)  2SWAP TUCK (S$D) SWAP MOVE  (S$D) + SWAP MOVE  (S$D) R> ;

\ STR$ HEX$ DMS$ INKEY$: the ROM makes the text in BASIC's string buffer, which the next one
\ reuses; it is copied into the ring, as an S+ result
: (S$KEEP) ( c-addr u -- c-addr' u ) DUP (S$ALLOT) SWAP 2DUP 2>R MOVE 2R> ;
: STR$ ( -- c-addr u ) ( B: r -- ) B>STR (S$KEEP) ;
: HEX$ ( -- c-addr u ) ( B: r -- ) (HEX$) (S$KEEP) ;
: DMS$ ( -- c-addr u ) ( B: r -- ) (DMS$) (S$KEEP) ;
: INKEY$ ( -- c-addr u ) (INKEY$) (S$KEEP) ;
