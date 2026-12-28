\ prelude.fs - machine words of Casio's FX-870P and VX-4 that are written in Forth and assembly
\ (--target fx870p and vx4 only). Compiled after lib/prelude.fs; a word ends up in the output only
\ if the program uses it.

\ ---- keyboard

\ KEY ( -- char ): wait for a key, with the cursor
: KEY
  CODE ( -- char )
        PHUW    $1
        CAL     rt_vx_key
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

\ ---- graphics: x 0-190, y 0-31 (y down), clipped. The dots are drawn on the display and in the
\ ROM's copy of it at 123Ch: 4 rows of 192 bytes, a byte for each column of 8 dots, bit 7 at the
\ top. The ROM draws the characters again when the display moves over the screen's 8 rows.

1 VALUE (GMODE)
\ GMODE ( n -- ): 0 clear the dots, 1 set them (the default), 2 or more invert them (XOR)
: GMODE 2 UMIN TO (GMODE) ;

\ the dots of mask in the columns x1 to x2 of a row: 0 <= x1 <= x2 <= 190, row 0-3
: (GBAR) ( x1 x2 row mask mode -- )
  CODE ( x1 x2 row mask mode -- )
        LD      $10,$0                  ; the mode
        PPUM    $0,8
        LD      $11,$0                  ; the mask
        LD      $9,$4                   ; the last column
        LD      $8,$6                   ; the column
        LD      $4,$2                   ; the row
        LDW     $12,&H123C
        ADW     $6,$12
        LDW     $12,192
gbar_1: SB      $2,$30
        JR      C,gbar_2
        ADW     $6,$12
        JR      gbar_1
gbar_2: PRE     IX,$6                   ; its dots in the ROM's copy
gbar_3: LD      $2,&H82                 ; where to write on the display: its left half
        LD      $3,$8
        SBC     $8,96
        JR      C,gbar_4
        LD      $2,&H92                 ; the right one
        SB      $3,96
gbar_4: BIU     $3                      ; half-bytes, in two pages of 96
        SBC     $3,96
        JR      C,gbar_5
        AD      $3,32
gbar_5: PPO     &HFF                    ; the command, then the data
        STLM    $2,3
        PPO     &HFE
gbar_6: LD      $0,(IX+$31)
        SBC     $10,2
        JR      Z,gbar_7
        OR      $0,$11
        ANC     $10,$30
        JR      NZ,gbar_8
gbar_7: XR      $0,$11
gbar_8: STI     $0,(IX+$31)
        STL     $0
        SBC     $8,$9
        JR      Z,gbar_9
        AD      $8,$30
        SBC     $8,96
        JR      Z,gbar_3
        JR      gbar_6
gbar_9: PPUW    $0
  END-CODE ;
: (GIN) ( x y -- flag ) 32 U< SWAP 191 U< AND ;
: (GDOT) ( x y mode -- )
  >R 2DUP (GIN) IF OVER SWAP DUP 3 RSHIFT SWAP $80 SWAP 7 AND RSHIFT R> (GBAR) ELSE 2DROP R> DROP THEN ;
: PSET ( x y -- ) (GMODE) (GDOT) ;
: PRESET ( x y -- ) 0 (GDOT) ;
\ the corners in order: the left and top one first
: (ORD) ( x1 y1 x2 y2 -- x3 y3 x4 y4 )
  ROT 2DUP MIN >R MAX >R 2DUP MIN -ROT MAX R> R> SWAP >R SWAP R> ;
0 VALUE (X1)  0 VALUE (Y1)  0 VALUE (X2)  0 VALUE (Y2)
: BOXF ( x1 y1 x2 y2 -- )
  (ORD) 31 MIN TO (Y2) 190 MIN TO (X2) 0 MAX TO (Y1) 0 MAX TO (X1)
  (X1) (X2) > IF EXIT THEN
  4 0 DO                                             \ the rows of 8 dots
    (Y1) I 3 LSHIFT - 0 MAX  (Y2) I 3 LSHIFT - 7 MIN  ( first and last line in it )
    2DUP > IF 2DROP ELSE
      7 SWAP - $FF SWAP LSHIFT $FF ROT RSHIFT AND    ( mask )
      (X1) (X2) ROT I SWAP (GMODE) (GBAR)
    THEN
  LOOP ;
0 VALUE (DX)  0 VALUE (DY)  0 VALUE (SX)  0 VALUE (SY)
: LINE ( x1 y1 x2 y2 -- )                            \ Bresenham's
  2OVER 2OVER ROT = >R = R> OR IF BOXF EXIT THEN
  2 PICK - DUP ABS NEGATE TO (DY) 0< 2* 1+ TO (SY)
  2 PICK - DUP ABS TO (DX) 0< 2* 1+ TO (SX)          ( x y )
  (DX) (DY) + (DX) (DY) NEGATE MAX 1+ 0 DO           ( x y err )
    >R 2DUP PSET R> DUP 2* >R
    R@ (DY) < 0= IF (DY) + ROT (SX) + -ROT THEN
    R> (DX) > 0= IF (DX) + SWAP (SY) + SWAP THEN
  LOOP DROP 2DROP ;
0 VALUE (BX1)  0 VALUE (BY1)  0 VALUE (BX2)  0 VALUE (BY2)
: BOX ( x1 y1 x2 y2 -- )                             \ each dot once, for GMODE 2
  (ORD) TO (BY2) TO (BX2) TO (BY1) TO (BX1)
  (BX1) (BY1) (BX2) OVER BOXF
  (BY1) (BY2) = IF EXIT THEN
  (BX1) (BY2) (BX2) OVER BOXF
  (BY2) (BY1) - 2 < IF EXIT THEN
  (BX1) (BY1) 1+ OVER (BY2) 1- BOXF
  (BX1) (BX2) <> IF (BX2) (BY1) 1+ OVER (BY2) 1- BOXF THEN ;
0 VALUE (CX)  0 VALUE (CY)  0 VALUE (CD)
: (CDOT) ( a b -- ) (CY) + SWAP (CX) + SWAP PSET ;
: (C4) ( a b -- )                                    \ the dots at +-a, +-b, each once
  2DUP (CDOT)  OVER IF OVER NEGATE OVER (CDOT) THEN
  DUP IF 2DUP NEGATE (CDOT)  OVER IF 2DUP NEGATE SWAP NEGATE SWAP (CDOT) THEN THEN 2DROP ;
: CIRCLE ( x y r -- )
  DUP 0< IF 2DROP DROP EXIT THEN
  -ROT TO (CY) TO (CX)  1 OVER - TO (CD)  0 SWAP     ( a b )
  BEGIN 2DUP > 0= WHILE
    2DUP (C4) 2DUP <> IF 2DUP SWAP (C4) THEN
    (CD) 0< IF OVER 2* 3 + ELSE 2DUP - 2* 5 + SWAP 1- SWAP THEN (CD) + TO (CD)
    SWAP 1+ SWAP
  REPEAT 2DROP ;

\ ---- time

\ MS ( u -- ): wait at least u milliseconds (921.6 clocks each)
: MS
  CODE ( u -- )
        JR      ms_3
ms_1:   LD      $2,50
ms_2:   SB      $2,$30
        JR      NZ,ms_2
        SBW     $0,$30
ms_3:   ANCW    $0,$0
        JR      NZ,ms_1
        PPUW    $0
  END-CODE ;
