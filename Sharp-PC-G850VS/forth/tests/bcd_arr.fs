\ Arrays: M(1,2) is stored row by row (M(0,0) M(0,1) M(0,2) M(1,0) ...), as BASIC's DIM and
\ ARRADDR do. BERASE C() frees C, BCLEAR empties the table and A-Z. At PAD, one cell each: the
\ value of M(1,0) read back, VARBOTTOM after BERASE and after BCLEAR, A after BCLEAR, then the
\ THROW codes: Q(1) not DIMed -1049, C(4) above DIM -1050, C(256) and C(-1) -11, a second DIM C
\ -1048, BERASE of a missing array 0, DIM Y(255,255) out of memory -1096, DIM Z(300) -11.
\ pkforth --float bcd
\ expect mem 7B00 0700C976007700000000E7FBE6FBF5FFF5FFE8FB0000B8FBF5FF
: E1  1 B@ Q() FDROP ;
: E2  4 B@ C() FDROP ;
: E3  256 B@ C() FDROP ;
: E4  -1 B@ C() FDROP ;
: E5  5 DIM C() ;
: E6  BERASE Q() ;
: E7  255 255 DIM Y(,) ;
: E8  300 DIM Z() ;
: MAIN  BCLEAR  1E B! A  3 DIM C()  1 2 DIM M(,)
  7E 1 0 B! M(,)  1 0 B@ M(,) F>S PAD !
  ['] E1 CATCH PAD 10 + !  ['] E2 CATCH PAD 12 + !  ['] E3 CATCH PAD 14 + !
  ['] E4 CATCH PAD 16 + !  ['] E5 CATCH PAD 18 + !  ['] E6 CATCH PAD 20 + !
  ['] E7 CATCH PAD 22 + !  ['] E8 CATCH PAD 24 + !
  BERASE C()  $79FC @ PAD 2 + !
  BCLEAR  $79FC @ PAD 4 + !  B@ A F>S PAD 6 + !  0 PAD 8 + ! ;
