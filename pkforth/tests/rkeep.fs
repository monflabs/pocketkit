\ A value stays right after it is also put on the return stack, changed or not, with and
\ without a call before it is taken back.
\ expect text 0 "10 5 7 14 7 4 3 9 3"
: NOP1 ;
: L0 5 >R R> DUP 2* >R R> . .
  7 >R R> DUP DUP 2* >R . R> . . ;
: L1 3 >R R@ 1+ R> SWAP >R NOP1 R> . .
  3 >R R@ DUP * R> SWAP >R NOP1 R> . . ;
: MAIN L0 L1 ;
