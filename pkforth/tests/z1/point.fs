\ POINT, on and off the screen; the dot that XOR sets, then clears; a figure with a corner
\ outside is not drawn.
\ expect text 0 "-1 0 0 0 -1 0"
\ expect text 1 "-1 0 0"
: MAIN
  PAGE 191 63 PSET 150 5 160 5 BOX
  191 63 POINT 191 62 POINT 192 0 POINT 0 64 POINT 155 5 POINT 155 6 POINT
  2 GMODE 9 9 PSET 9 9 POINT  9 9 PSET 9 9 POINT  1 1 200 20 BOX 1 1 POINT
  PAGE 6 0 DO 8 I - PICK . LOOP CR ROT . SWAP . . ;
