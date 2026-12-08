\ DRAW, VIEW and REVERSE at the cursor (bytes are 8-dot columns, bit 0 at the top);
\ the cursor does not move.
\ expect pixel 18 8 1
\ expect pixel 18 9 0
\ expect pixel 19 9 1
\ expect pixel 20 10 1
\ expect pixel 21 8 0
\ expect pixel 5 0 1
\ expect pixel 0 7 1
\ expect pixel 11 0 0
\ expect mem 7B00 010307
\ expect text 2 "3 1"
CREATE PAT 1 C, 3 C, 7 C,
: MAIN  PAGE ." AB" 0 0 AT-XY 1 REVERSE
  3 1 AT-XY PAT 3 DRAW PAD 3 VIEW X@ Y@ 0 2 AT-XY SWAP . . ;
