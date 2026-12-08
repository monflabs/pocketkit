\ MONITOR: look at and change the memory, as the machine's own monitor does, with a search.
\ Commands, numbers in hexadecimal:
\   D addr               dump 20 bytes from addr, in hexadecimal and as text; D alone, or an
\                        empty line, goes on from where the last dump ended
\   S addr b1 b2 ...     set bytes from addr
\   F start end b1 ...   find the bytes b1... between start and end (8 places at most)
\   C start length       the 16-bit sum of length bytes, to check that a block is unchanged
\   Q                    quit
\ The ROM is at 8000h-FFFFh (C000h-FFFFh is the bank selected), the system's work area at
\ 7700h-7FFFh; this program is at 0100h.
\ Shows: regular Forth: a line read with ACCEPT and cut into words, >NUMBER in BASE 16,
\ pictured numeric output (<# # #>), C@ C! and COMPARE on memory, CASE on characters.
\
\ The test writes "HELLO!" at 7B00h (PAD), dumps it, finds "LO" in it and sums those 2 bytes.
\ setup keys 0A 1E 3C 15 24 24 1E 34 3D 1E 34 35 1E 34 13 1E 34 13 1E 34 0C 1E 2D 2C 28 0B 1E 3C 15 24 24 28 0C 1E 3C 15 24 24 1E 3C 13 24 24 1E 34 13 1E 34 0C 28 13 1E 3C 15 24 2E 1E 2D 28 02 28
\ expect text 0 "7B03"
\ expect text 1 "1 FOUND"
\ expect text 2 "*C 7B03 2"
\ expect text 3 "SUM 009B"
\ expect text 4 "*Q"

CREATE BUF 32 ALLOT
CREATE PATTERN 16 ALLOT  VARIABLE #PATTERN
VARIABLE ADDRESS                        \ where the next dump starts
2VARIABLE REST                          \ what is left of the command line

\ The next word of the command line
: NEXT-WORD ( -- c-addr u )
  REST 2@ BL TRIM  2DUP S"  " SEARCH 0= IF 2DROP 2DUP + 0 THEN
  2DUP REST 2!  NIP - ;

\ The next number of the command line, if there is one
: NUMBER? ( -- u true | false )
  NEXT-WORD  DUP 0= IF NIP EXIT THEN
  0 0 2SWAP >NUMBER NIP NIP  IF DROP FALSE ELSE TRUE THEN ;

: .BYTE ( c -- )     0 <# # # #> TYPE ;
: .ADDRESS ( a -- )  0 <# # # # # #> TYPE ;
: .TEXT ( c -- )     DUP BL 127 WITHIN 0= IF DROP '.' THEN EMIT ;

: DUMP-ROW ( a -- )
  DUP .ADDRESS  4 0 DO SPACE DUP I + C@ .BYTE LOOP
  SPACE  4 0 DO DUP I + C@ .TEXT LOOP  DROP CR ;
: DUMP-COMMAND
  NUMBER? IF ADDRESS ! THEN
  5 0 DO ADDRESS @ DUMP-ROW  4 ADDRESS +! LOOP ;

: SET-COMMAND
  NUMBER? 0= IF ." S ADDR BYTES" CR EXIT THEN
  DUP ADDRESS !  BEGIN NUMBER? WHILE OVER C! 1+ REPEAT DROP ;

: READ-PATTERN
  0 #PATTERN !
  BEGIN #PATTERN @ 16 < IF NUMBER? ELSE FALSE THEN WHILE
    PATTERN #PATTERN @ + C!  1 #PATTERN +!
  REPEAT ;
: FIND-COMMAND
  NUMBER? 0= IF ." F START END BYTES" CR EXIT THEN
  NUMBER? 0= IF DROP ." F START END BYTES" CR EXIT THEN     ( start end )
  READ-PATTERN  #PATTERN @ 0= IF 2DROP ." BYTES?" CR EXIT THEN
  #PATTERN @ - 1+  SWAP  0 -ROT                      ( found end' start )
  ?DO
    I #PATTERN @ PATTERN #PATTERN @ COMPARE 0= IF
      I .ADDRESS SPACE  1+  DUP 8 = IF LEAVE THEN
    THEN
  LOOP
  ?DUP IF CR 0 .R ."  FOUND" ELSE ." NOT FOUND" THEN CR ;

: SUM-COMMAND
  NUMBER? 0= IF ." C START LENGTH" CR EXIT THEN
  NUMBER? 0= IF DROP ." C START LENGTH" CR EXIT THEN
  0 -ROT  OVER + SWAP ?DO I C@ + LOOP  ." SUM " .ADDRESS CR ;

: COMMAND ( c-addr u -- flag )                        \ false to quit
  REST 2!  NEXT-WORD  DUP 0= IF 2DROP DUMP-COMMAND TRUE EXIT THEN
  DROP C@ 32 OR CASE
    'd' OF DUMP-COMMAND ENDOF
    's' OF SET-COMMAND ENDOF
    'f' OF FIND-COMMAND ENDOF
    'c' OF SUM-COMMAND ENDOF
    'q' OF FALSE EXIT ENDOF
    ." D S F C Q" CR
  ENDCASE TRUE ;

: MAIN
  HEX PAGE ." MONITOR  D S F C Q" CR
  $8000 ADDRESS !
  BEGIN ." *" BUF 30 ACCEPT CR  BUF SWAP COMMAND 0= UNTIL
  DECIMAL ;
