\ With --size, F+ F- F* F/ FTRUNC FLOOR FROUND D>F F>D are calls to shared routines that take
\ their operands off the stack: a word made of one of them (its xt) is not a leaf.
\ pkforth --float f32
\ pkforth --size
\ floats
\ expect text 0 "3. 3.5 .25 -.5"
\ expect text 1 "2. 2. 3. 7. 9"
\ expect text 2 "inf inf -11 7"
2VARIABLE BIG 3.4E38 BIG 2!
: L0 1.5E 2E ['] F* EXECUTE F.  1.5E 2E ['] F+ EXECUTE F.  1E 4E ['] F/ EXECUTE F.
  1.5E 2E ['] F- EXECUTE F.
  CR 2.7E ['] FTRUNC EXECUTE F.  2.7E ['] FLOOR EXECUTE F.
  2.7E ['] FROUND EXECUTE F.  7 S>D ['] D>F EXECUTE F.  9E ['] F>D EXECUTE D. ;
: L1 CR BIG 2@ 10E ['] F* EXECUTE F.  1E 0E ['] F/ EXECUTE F.
  1E30 ['] F>D CATCH . 2DROP  7 . ;
\ The output fits the PC-G850VS's 24-column screen.
: MAIN L0 L1 ;
