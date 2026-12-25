\ HEX$, DMS$ and INKEY$, BASIC's results. At PAD, each as a length then its characters:
\ HEX$ 255, HEX$ -1 (10 digits, as BASIC), DMS$ 12.5 (DFh is the degree sign), INKEY$ while A is
\ held down, INKEY$ once no key is down; then the THROW code of HEX$ 1E10 (BASIC's error 33h).
\ pkforth --float bcd
\ setup keys 09
\ setup keybusy 200000
\ expect mem 7B00 0246460A46464646464646464646063132DF333027014100F5FF
CREATE OUT 0 ,
: PUT ( c-addr u -- ) DUP OUT @ C! OUT @ 1+ SWAP MOVE  OUT @ DUP C@ + 1+ OUT ! ;
: E1  1E10 HEX$ ;
: MAIN  PAD OUT !  255E HEX$ PUT  -1E HEX$ PUT  12.5E DMS$ PUT
  BEGIN KEY? UNTIL INKEY$ PUT  KEY-CLEAR INKEY$ PUT  ['] E1 CATCH OUT @ ! ;
