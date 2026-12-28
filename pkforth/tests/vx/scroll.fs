\ The ROM's screen has 8 rows; the display shows the 4 around the cursor, and rows scroll after
\ the last one. (The display's rows are checked: the first is row 4 of the screen.)
\ expect text 0 "7"
\ expect text 1 "8"
\ expect text 2 "9"
\ expect text 3 "7"
: MAIN PAGE 10 0 DO I . CR LOOP Y@ . ;
