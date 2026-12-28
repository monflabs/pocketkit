\ MS waits, on the machine's clock of 921.6 kHz; BEEP sounds the buzzer.
\ expect beeps
\ expect text 0 "OK"
: MAIN BEEP 1000 MS PAGE ." OK" ;
