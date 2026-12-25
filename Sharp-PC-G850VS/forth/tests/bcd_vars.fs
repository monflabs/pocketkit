\ BASIC's fixed variables with B@ and B!: A is set as BASIC would (12.5) and D$ = "XY"; the
\ program writes B = A * 2, C$ (truncated to 7 characters), F = SQR 2 rounded to 10 digits as
\ BASIC stores it, and the length of D$ at PAD. With a float stack of 4 numbers (--fstack).
\ pkforth --float bcd --fstack 4
\ setup w 78C8 0010125000000000
\ setup w 78B0 F558590000000000
\ expect mem 78C0 0010250000000000
\ expect mem 78B8 F548454C4C4F0000
\ expect mem 78A8 F541424344454647
\ expect mem 78A0 0000141421356200
\ expect mem 7B00 0200
: MAIN  B@ A 2E F* B! B  S" HELLO" B! C$  S" ABCDEFGHIJ" B! E$  2E FSQRT B! F
  B@ D$ PAD ! DROP ;
