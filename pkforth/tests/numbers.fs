\ The words that print numbers. BASE is changed here, so that its value is not taken as a constant;
\ tests/numbers10.fs is the same without a change.
\ expect text 0 "0 1 -1 9 10 -10 255"
\ expect text 1 "FF -FF A 0 1010 -1"
\ expect text 2 "123456 -123456"
\ expect cells=16 text 3 "-32768 32768 65535"
\ expect cells=24 text 3 "-8388608 8388608 16777215"
\ expect cells=32 text 3 "-2147483648 2147483648 4294967295"
\ expect text 4 "[  42][ -42][42][ 200]"
\ expect text 5 "7 <12.34> <-0.05> Z 10"
-1 1 RSHIFT INVERT CONSTANT MINN
: CENTS ( n -- ) DUP ABS 0 <# # # '.' HOLD #S ROT SIGN #> '<' EMIT TYPE '>' EMIT SPACE ;
: BOX ( n w -- ) '[' EMIT .R ']' EMIT ;
VARIABLE X
: MAIN
  0 . 1 . -1 . 9 . 10 . -10 . 255 U. CR
  HEX 255 . -255 . 10 U. 0 U. 2 BASE ! 10 . -1 . DECIMAL CR
  123456. D. -123456. D. CR
  MINN . MINN U. -1 U. CR
  42 4 BOX -42 4 BOX 42 0 BOX '[' EMIT 200 4 U.R ']' EMIT CR
  7 X ! X ? 1234 CENTS -5 CENTS
  35 36 BASE ! . 36 . DECIMAL ;
