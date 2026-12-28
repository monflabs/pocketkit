\ Long addresses of the 8086 family ( seg off ): @L !L C@L C!L MOVEL NORML, and DS and CS, the
\ segments of the data and of the code; with constant segments and offsets, through DS and
\ into memory outside the program (segment 3000h, free on pkforth's 8086 machine; on the others,
\ a segment that starts in a buffer).
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ machine only: the evaluator has no memory outside the program
\ family 8086
\ expect text 0 "1234 34 12 1234"
\ expect text 1 "ABCD AB CD 77CD 77CD"
\ expect text 2 "ABCDEF BCDEFF ABABAB"
\ expect text 3 "3123 4 1000 F 0 0"
\ expect text 4 "-1 -1 0 1 2 3 4 0"
\ expect text 5 "5678 EE12 0"

VARIABLE V
VARIABLE SEG  HEX
TARGET-8086 [IF]
3000 CONSTANT OUTSIDE  : SET-SEG OUTSIDE SEG ! ;
[ELSE]
CREATE ROOM 70 ALLOT  : SET-SEG DS ROOM F + NORML DROP SEG ! ;  : OUTSIDE SEG @ ;
[THEN]
CREATE BUF 41 C, 42 C, 43 C, 44 C, 45 C, 46 C, 46 C, 0 C,
CREATE BUF2 8 ALLOT
: FAR ( off -- seg off )  SEG @ SWAP ;
: SHOW ( a -- )  6 TYPE SPACE ;
: SUML ( seg off n -- sum )  0 SWAP 0 DO >R 2DUP I + C@L R> + LOOP NIP NIP ;

: MAIN  HEX SET-SEG
  1234 V !  DS V @L .  DS V C@L .  DS V 1+ C@L .  V @ . CR
  ABCD 10 FAR !L  10 FAR @L U.  11 FAR C@L .  10 FAR C@L .
  77 11 FAR C!L  10 FAR @L .  SEG @ 10 @L . CR
  DS BUF 20 FAR 8 MOVEL               \ out, and back
  20 FAR DS BUF2 8 MOVEL  BUF2 SHOW
  21 FAR 20 FAR 7 MOVEL  20 FAR DS BUF2 6 MOVEL  BUF2 SHOW   \ overlapping, the second as CMOVE does
  DS BUF DS BUF2 8 MOVEL  DS BUF2 DS BUF2 2 + 4 MOVEL  BUF2 SHOW CR
  3000 1234 NORML SWAP . .  0FFF 1F NORML DROP .  0 F NORML . .  0 0 NORML DROP . CR
  DS BUF 1- NORML 1+ C@L 41 = .                \ the same byte
  CS 0= TARGET-FX890P TARGET-Z1GR OR = .  0 . 4 0 DO I 30 I + FAR C!L LOOP
  1 30 FAR C!L 2 31 FAR C!L 3 32 FAR C!L 4 33 FAR C!L
  4 0 DO I 30 + FAR C@L . LOOP  0 . CR
  5678 OUTSIDE 40 !L  OUTSIDE 40 @L .  EE12 SEG @ 40 2DUP 2>R !L 2R> @L U.
  SEG @ 30 4 SUML A - . ;
