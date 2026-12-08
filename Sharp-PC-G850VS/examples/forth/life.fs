\ LIFE: John Conway's Game of Life on the whole screen, 144 x 48 cells, one dot each.
\ A cell with 2 or 3 live neighbours lives on, a dead cell with exactly 3 comes to life, all
\ others die. Choose 1 for Gosper's glider gun, which sends a new glider every 30 generations,
\ or 2 for a random soup (another one at each run), then the number of generations. A key
\ stops the run early. Outside the screen, every cell is dead.
\ Shows: the screen as data. A grid is in the screen's own format, as DRAW takes it: 6 rows
\ of 144 bytes, one byte for 8 cells one above the other. The next generation of 8 cells is
\ computed at once, with AND, OR and XOR on these bytes (bit-sliced adders), and a row of the
\ screen is drawn with one DRAW.
\
\ The test: the glider gun for 60 generations; a glider it fired is at 32-34, 19-21. All 6912
\ cells were compared with a simulation in Python; the test checks a few of them.
\ setup keys 2C 36 24 28
\ expect pixel 2 6 1
\ expect pixel 3 7 1
\ expect pixel 36 4 1
\ expect pixel 37 5 1
\ expect pixel 30 2 0
\ expect pixel 32 19 1
\ expect pixel 34 19 1
\ expect pixel 33 20 1
\ expect pixel 34 20 1
\ expect pixel 33 21 1
\ expect pixel 33 19 0
\ expect pixel 32 20 0

144 CONSTANT W                          \ cells across
W 2 + CONSTANT STRIDE                   \ a row of the grid, with a dead column at each end
8 STRIDE * CONSTANT GRID-SIZE           \ 6 rows of the screen, and a dead row above and below

CREATE OLD GRID-SIZE ALLOT
CREATE NEW GRID-SIZE ALLOT
CREATE BUF 8 ALLOT
VARIABLE SEED  1 SEED !

\ The byte of 8 cells at column x of screen row r (0-5)
: CELLS@ ( grid r x -- addr )  1+ SWAP 1+ STRIDE * + + ;

: SET-CELL ( x y -- )  8 /MOD  ROT OLD -ROT CELLS@  ( bit addr )
  SWAP 1 SWAP LSHIFT OVER C@ OR SWAP C! ;

\ A generation is computed one screen row at a time, on 8 cells at once: the bytes hold numbers
\ written down their bits (bit-sliced), bit i of P0 and P1 the count (0-2) of the live cells
\ above and below cell i of a column, bit i of F0 and F1 the count (0-3) with the cell itself.
\ A cell's neighbours are then F of the column on its left, P of its own and F of the one on
\ its right, added with AND, OR and XOR as a circuit adds bits.
CREATE P0 STRIDE ALLOT  CREATE P1 STRIDE ALLOT
CREATE F0 STRIDE ALLOT  CREATE F1 STRIDE ALLOT

\ P and F of the columns of screen row r, and of the dead columns at its ends. The flag is
\ false if there is no live cell in the row, nor in the rows next to it.
: SUMS ( r -- flag )
  0 SWAP OLD SWAP 0 CELLS@ 1-                            ( any base )
  STRIDE 0 DO
    DUP I +                                              ( base addr )
    DUP C@ 2*  OVER STRIDE - C@ 7 RSHIFT OR 255 AND      \ each cell's upper neighbour
    OVER C@ 2/  2 PICK STRIDE + C@ 1 AND 7 LSHIFT OR     \ and its lower one
    2DUP XOR  DUP I P0 + C!  -ROT AND  DUP I P1 + C!     ( base addr p0 p1 )
    ROT C@  ROT 2DUP XOR I F0 + C!  AND OR I F1 + C!     ( any base )
    SWAP I F0 + C@ OR I F1 + C@ OR SWAP
  LOOP DROP ;

\ Adders of 8 bits at once: half (2 inputs) and full (3), giving the sum and the carry
: HALF-ADD ( a b -- sum carry )  2DUP XOR -ROT AND ;
: FULL-ADD ( a b c -- sum carry )
  >R 2DUP AND -ROT XOR  DUP R@ AND ROT OR  SWAP R> XOR SWAP ;

\ The next state of screen row r, into NEW. The count of neighbours is s2 s1 s0; a count of 8
\ gives s2 s1 s0 = 0 0 0, which kills the cell as 8 does. A cell lives with 3 neighbours
\ (s1 and s0), or with 2 (s1) if it is alive.
: NEXT-ROW ( r -- )
  DUP SUMS 0= IF  NEW SWAP 0 CELLS@ W ERASE  EXIT THEN
  NEW SWAP 0 CELLS@                                      ( dest )
  W 0 DO
    I F0 + C@  I 2 + F0 + C@  I 1+ P0 + C@  FULL-ADD     ( dest s0 c )
    I F1 + C@  I 2 + F1 + C@  I 1+ P1 + C@  FULL-ADD     ( dest s0 c s c' )
    >R HALF-ADD R> XOR                                   ( dest s0 s1 s2 )
    INVERT AND  SWAP  2 PICK OLD NEW - + C@ OR  AND      ( dest cells )
    OVER C!  1+
  LOOP DROP ;

: GENERATION  6 0 DO I NEXT-ROW LOOP  NEW OLD GRID-SIZE MOVE ;

: SHOW  6 0 DO  0 I AT-XY  OLD I 0 CELLS@ W DRAW  LOOP ;

\ Gosper's glider gun, as x y pairs, drawn 2 cells from the top left corner
CREATE GUN
  24 C, 0 C,  22 C, 1 C,  24 C, 1 C,  12 C, 2 C,  13 C, 2 C,  20 C, 2 C,  21 C, 2 C,
  34 C, 2 C,  35 C, 2 C,  11 C, 3 C,  15 C, 3 C,  20 C, 3 C,  21 C, 3 C,  34 C, 3 C,
  35 C, 3 C,   0 C, 4 C,   1 C, 4 C,  10 C, 4 C,  16 C, 4 C,  20 C, 4 C,  21 C, 4 C,
   0 C, 5 C,   1 C, 5 C,  10 C, 5 C,  14 C, 5 C,  16 C, 5 C,  17 C, 5 C,  22 C, 5 C,
  24 C, 5 C,  10 C, 6 C,  16 C, 6 C,  24 C, 6 C,  11 C, 7 C,  15 C, 7 C,  12 C, 8 C,
  13 C, 8 C,
HERE GUN - 2/ CONSTANT GUN-CELLS
: PUT-GUN  GUN-CELLS 0 DO  GUN I 2* + DUP C@ 2 +  SWAP 1+ C@ 2 +  SET-CELL  LOOP ;

\ A random soup, about one cell in four alive, from a linear congruential generator. Its
\ seed is kept in the program's memory, so another run gives another soup.
: RANDOM ( -- u )  SEED @ 31421 * 6927 + DUP SEED ! 8 RSHIFT ;
: PUT-SOUP  6 0 DO W 0 DO  RANDOM RANDOM AND  OLD J I CELLS@ C!  LOOP LOOP ;

: CHOOSE ( -- n )
  PAGE ." GAME OF LIFE" CR ." 1 GLIDER GUN  2 SOUP" CR
  BEGIN KEY DUP '1' = OVER '2' = OR 0= WHILE DROP REPEAT '0' - ;

: MAIN
  OLD GRID-SIZE ERASE  NEW GRID-SIZE ERASE
  CHOOSE 1 = IF PUT-GUN ELSE PUT-SOUP THEN
  ." GENERATIONS? " BUF 5 ACCEPT  BUF SWAP 0 0 2SWAP >NUMBER 2DROP D>S
  SHOW
  0 ?DO  GENERATION SHOW  KEY? IF LEAVE THEN  LOOP ;
