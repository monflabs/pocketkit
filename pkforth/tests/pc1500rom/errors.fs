\ The ROM's errors as THROW codes: division by zero -42, SQR -1 and LN 0 -46, overflow -43, F>S out
\ of range -11; VAL of an exponent above 99 -1016; the variables: Q(1) without a DIM -1006, C(4)
\ above DIM -1009, C(256) and C(-1) -11, a second DIM C -1005, no room -1010, DIM Z(300) -11. The
\ data stack is as it was, and BCLEAR empties the variables.
\ pkforth --float bcd
\ expect text 0 "-42 -46 -46 -43 -43"
\ expect text 1 "-11 -11 -1016 -1006 -1009"
\ expect text 2 "-11 -11"
\ expect text 3 "-1005 -1010 -11 0 0. 0 7"
: T ( xt -- ) CATCH . ;
: E1  1E 0E F/ ;
: E2  -1E FSQRT ;
: E3  0E FLN ;
: E4  9E99 FSQU ;
: E5  70E FFACT ;
: E6  65536E F>S ;
: E7  -32769E F>S ;
: E8  S" 10E99" VAL ;
: F1  1 B@ Q() ;
: F2  4 B@ C() ;
: F3  256 B@ C() ;
: F4  -1 B@ C() ;
: F5  5 DIM C() ;
: F6  255 255 DIM Y(,) ;
: F7  300 DIM Z() ;
: F8  255 DIM Z$()*80 ;
: MAIN  7 1E B! A  S" Q" B! Q$  3 DIM C()
  ['] E1 T ['] E2 T ['] E3 T ['] E4 T ['] E5 T CR ['] E6 T ['] E7 T
  ['] E8 T ['] F1 T ['] F2 T CR ['] F3 T ['] F4 T CR
  ['] F5 T ['] F6 T ['] F7 T BCLEAR ['] F5 T B@ A F.  B@ Q$ NIP .  . ;
