\ A DOS program's keyboard words and its cursor. The keys are typed ahead; the cursor's words
\ go to the BIOS, whose stand-in in i86sim follows the characters written.
\ setup abc<8>d<13>q<0><72>zz
\ expect text 1 "abd 113 328 0"
\ expect text 2 "xy 2 2"
CREATE B 20 ALLOT
: MAIN
  B 20 ACCEPT CR B SWAP TYPE SPACE KEY . KEY? DROP GETKEY . KEY-CLEAR INKEY . KEY? IF ." ?" THEN CR
  ." xy" X@ Y@ SWAP SPACE . . 40 10 AT-XY X@ 40 <> Y@ 10 <> OR IF ." BAD" THEN 3 X! 4 Y! X@ 3 <> Y@ 4 <> OR IF ." BAD" THEN ;
