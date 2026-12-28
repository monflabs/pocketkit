\ The graphics words, by the dots of the display.
\ expect pixel 0 0 1
\ expect pixel 191 31 1
\ expect pixel 100 10 0
\ expect pixel 101 10 1
\ expect pixel 10 5 1
\ expect pixel 20 5 1
\ expect pixel 40 5 0
\ expect pixel 41 5 1
\ expect pixel 50 20 1
\ expect pixel 60 25 1
\ expect pixel 55 22 0
\ expect pixel 50 25 1
\ expect pixel 70 3 1
\ expect pixel 75 6 1
\ expect pixel 76 6 0
\ expect pixel 70 7 0
\ expect pixel 140 6 1
\ expect pixel 140 26 1
\ expect pixel 130 16 1
\ expect pixel 140 16 0
\ expect pixel 72 4 0
: MAIN
  PAGE 0 0 PSET 191 31 PSET 192 0 PSET 0 64 PSET -1 5 PSET
  101 10 PSET 100 10 PSET 100 10 PRESET
  10 5 41 5 LINE 0 GMODE 40 5 PSET 1 GMODE
  60 25 50 20 BOX  75 6 70 3 BOXF  2 GMODE 72 4 PSET 1 GMODE
  150 5 160 5 BOX  140 16 10 CIRCLE ;
