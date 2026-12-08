\ The graphics words: PSET PRESET POINT LINE BOX BOXF CIRCLE PAINT GCURSOR GPRINT, GMODE (XOR)
\ and GPATTERN (dashes), and CATCH of a bad PAINT pattern. Results of POINT and CATCH at PAD.
\ expect pixel 2 2 1
\ expect pixel 3 2 0
\ expect pixel 10 40 1
\ expect pixel 60 40 1
\ expect pixel 61 40 0
\ expect pixel 70 5 1
\ expect pixel 100 5 1
\ expect pixel 85 5 1
\ expect pixel 85 20 1
\ expect pixel 85 12 0
\ expect pixel 120 10 1
\ expect pixel 120 20 0
\ expect pixel 112 20 1
\ expect pixel 90 15 1
\ expect pixel 90 45 1
\ expect pixel 90 30 0
\ expect pixel 30 30 1
\ expect pixel 33 30 1
\ expect pixel 34 30 0
\ expect pixel 37 30 0
\ expect pixel 5 19 1
\ expect pixel 5 18 0
\ expect pixel 6 18 1
\ expect pixel 50 30 1
\ expect pixel 45 27 1
\ expect pixel 62 30 0
\ expect mem 7B00 01000000FFFFFFFFE8FF
CREATE ARROW 16 C, 40 C, 18 C, 253 C, 18 C, 40 C, 16 C,
: MAIN  PAGE
  2 2 PSET 3 2 PSET 3 2 PRESET
  10 40 60 40 LINE
  70 5 100 20 BOX
  110 10 130 30 BOXF  2 GMODE 115 15 125 25 BOXF 1 GMODE
  90 30 15 CIRCLE
  30 30 37 30 $F000 GPATTERN LINE -1 GPATTERN
  5 22 GCURSOR ARROW 7 GPRINT
  40 24 60 36 BOX 50 30 6 PAINT
  2 2 POINT PAD ! 3 2 POINT PAD 2 + ! 200 0 POINT PAD 4 + ! 0 -1 POINT PAD 6 + !
  0 0 9 ['] PAINT CATCH PAD 8 + ! 2DROP DROP ;
