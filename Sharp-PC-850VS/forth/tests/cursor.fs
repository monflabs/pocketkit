\ The cursor words, machine words of the PC-G850VS (24x6 screen): AT-XY X! Y! X@ Y@,
\ also through an execution token.
\ expect text 0 "AB"
\ expect text 2 "          here"
\ expect text 3 "   Y"
\ expect text 4 "14 2 4 3"
: MAIN  PAGE ." AB"
  10 2 AT-XY ." here" X@ Y@             ( 14 2 )
  3 Y! 3 X! ." Y" X@ ['] Y@ EXECUTE     ( 14 2 4 3 )
  0 4 AT-XY 2SWAP SWAP . . SWAP . . ;
