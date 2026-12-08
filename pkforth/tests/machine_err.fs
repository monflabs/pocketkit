\ Machine words on a target that does not have them are compile errors that name the targets
\ that have them: here the PC-G850VS words, with --target z80.
\ pkforth --target z80
\ (Only code that MAIN reaches is checked: MAIN calls PART2.)
\ error AT-XY is only available with --target g850
\ error GETKEY is only available with --target g850
\ error INKEY is only available with --target g850
\ error DRAW is only available with --target g850
\ error REVERSE is only available with --target g850
\ error BEEP is only available with --target g850
\ error SOUND is only available with --target g850
\ error PIN@ is only available with --target g850
\ error CLOSE-FILE is only available with --target g850
\ error SIO-KEY is only available with --target g850
\ error PRT-OPEN is only available with --target g850
\ error POINT is only available with --target g850
\ error B# is only available with --target g850
\ error S>B is only available with --target g850
\ error B. is only available with --target g850
\ error B@ is only available with --target g850
\ error B! is only available with --target g850
: PART2  1 2 3 SOUND PIN@ CLOSE-FILE SIO-KEY PRT-OPEN 1 2 POINT ;
: PART3  B# 1.5 3 S>B B+ B. B@ A B! B$ ;
: UNUSED  B# 2 B. ;   \ not reached: not checked
: MAIN  1 2 AT-XY GETKEY INKEY + DROP PAD 3 DRAW 2 REVERSE BEEP PART2 PART3 ;
