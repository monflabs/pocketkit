\ The screen of Casio's FX-870P and VX-4: the cursor, new lines, BS, CR, TAB, PAGE, the wrap at 32 columns.
\ expect text 0 "ABX  9 1    THERE"
\ expect text 1 "Yello            31 1"
\ expect text 2 "abcdefghijklmnopqrstuvwxyz012345"
\ expect text 3 "6789 4 3 !"
: MAIN
  ." GONE" PAGE ." ABC" 8 EMIT ." X" CR
  ." hello" 13 EMIT ." Y"
  12 0 AT-XY ." THERE" 5 0 AT-XY 9 X! X@ 5 X! . Y@ 1+ .
  17 1 AT-XY 31 X! X@ 17 X! . Y@ . CR
  ." abcdefghijklmnopqrstuvwxyz0123456789" X@ Y@ SPACE SWAP . . ." !" ;
