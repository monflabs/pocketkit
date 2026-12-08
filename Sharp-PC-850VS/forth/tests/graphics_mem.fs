\ CIRCLE and PAINT need 1440 free bytes after the BASIC program: with BASEND (79E3h) moved up
\ to 7500h, the ROM fails with error 60h and the words throw -(1000+60h) = -1096.
\ setup w 79E3 0075
\ expect mem 7B00 B8FBB8FB
: MAIN  PAGE 50 20 10 ['] CIRCLE CATCH PAD ! 2DROP DROP
  50 20 1 ['] PAINT CATCH PAD 2 + ! 2DROP DROP $201C $79E3 ! ;
