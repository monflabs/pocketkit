\ TICKS counts tenths of a second, MS waits, BEEP sounds the buzzer.
\ expect beeps
\ expect text 0 "-1 -1"
: MAIN BEEP PAGE TICKS 1000 MS TICKS SWAP - DUP 10 13 WITHIN . TICKS 1 MS TICKS SWAP - 1 4 WITHIN . DROP ;
