\ SOUND: 2 beeps of 100 cycles (as BASIC's BEEP 2,0,100); rt850 counts 199 rising edges,
\ because the line stays high in the pause (Sharp-PC-G850VS/docs/04, 4.7).
\ expect beeps
\ expect out 18
\ expect mem 7B00 2A00
: MAIN  2 0 100 SOUND 0 0 0 SOUND 42 PAD ! ;
