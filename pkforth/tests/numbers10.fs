\ The words that print numbers, in a program that never changes BASE: BASE @ is the constant 10, and
\ no digit is a letter (fold_base and the peephole of UM/MOD, src/analyze/opt.c).
\ expect text 0 "0 1 -1 9 10 -10 255"
\ expect text 1 "0 123456 -123456 10"
\ expect cells=16 text 2 "-32768 32768 65535"
\ expect cells=24 text 2 "-8388608 8388608 16777215"
\ expect cells=32 text 2 "-2147483648 2147483648 4294967295"
\ expect text 3 "[  42][ -42][42][ 200]"
\ expect text 4 "3 F 5 2 1"
: BOX ( n w -- ) '[' EMIT .R ']' EMIT ;
-1 1 RSHIFT INVERT CONSTANT MINN
\ remainders that can be above the limit keep their test
: DIG ( u -- ) 0 16 UM/MOD SWAP DUP 9 > IF 7 + THEN '0' + EMIT SPACE DROP ;
: LIM ( u -- n ) 0 6 UM/MOD SWAP DUP 4 > IF DROP 5 THEN NIP ;
: MAIN
  0 . 1 . -1 . 9 . 10 . -10 . 255 U. CR
  0. D. 123456. D. -123456. D. BASE @ . CR
  MINN . MINN U. -1 U. CR
  42 4 BOX -42 4 BOX 42 0 BOX '[' EMIT 200 4 U.R ']' EMIT CR
  3 DIG 31 DIG 11 LIM . 8 LIM . 13 LIM . ;
