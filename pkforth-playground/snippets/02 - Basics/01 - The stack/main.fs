\ Numbers go on the stack; . takes the top one and prints it.

: MAIN ( -- )
  ." 1 2 3 . . .     " 1 2 3 . . . CR         \ the last one in is the first one out
  ." 5 DUP . .       " 5 DUP . . CR           \ a copy
  ." 1 2 SWAP . .    " 1 2 SWAP . . CR        \ exchange
  ." 1 2 OVER . . .  " 1 2 OVER . . . CR      \ a copy of the second
  ." 1 2 3 ROT . . . " 1 2 3 ROT . . . CR     \ the third comes on top
  ." 7 8 9 .S        " 7 8 9 .S               \ show them all, and keep them
  2DROP DROP ;
