\ The ROM's errors as THROW codes: division by zero -42, illegal argument (SQR -1) -46,
\ overflow -43, B>S out of range -11, and a type mismatch (a string read as a number, a number
\ read as a string) -1144. The codes are stored at PAD.
\ setup w 78C8 F548490000000000
\ setup w 78C0 0010125000000000
\ expect mem 7B00 D6FFD2FFD5FFF5FF88FB88FB
: E1  B# 1 B# 0 B/ ;
: E2  B# -1 BSQR ;
: E3  B# 9E99 BSQU ;
: E4  B# 40000 B>S DROP ;
: E5  B@ A ;
: E6  B@ B$ 2DROP ;
: MAIN  ['] E1 CATCH PAD !  ['] E2 CATCH PAD 2 + !  ['] E3 CATCH PAD 4 + !
  ['] E4 CATCH PAD 6 + !  ['] E5 CATCH PAD 8 + !  ['] E6 CATCH PAD 10 + ! ;
