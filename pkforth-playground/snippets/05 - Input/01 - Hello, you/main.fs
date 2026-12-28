\ Reads a line, then a key.

CREATE NAME 20 ALLOT

: MAIN ( -- )
  ." What is your name? "  NAME 20 ACCEPT CR
  ." Hello " NAME SWAP TYPE ." !" CR
  ." Press a key: " KEY  DUP EMIT ."  is " . CR ;
