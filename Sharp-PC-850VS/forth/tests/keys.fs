\ ACCEPT (Forth850's line editor): type HELLO, move left twice, BS, then RETURN.
\ setup keys 0E 04 29 29 32 21 21 3A 28
\ expect text 0 ">HELO"
\ expect text 1 "[HELO] 4"
: MAIN  PAGE ." >" PAD 20 ACCEPT CR ." [" PAD OVER TYPE ." ] " . ;
