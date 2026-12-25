\ BASIC's string functions on Forth strings. At PAD: the results of LEFT$ RIGHT$ MID$ (parts of
\ the string itself), joins with S+ (nested: three results alive at once), CHR$ and STR$, each
\ as a length then its characters; then LEN, ASC, ASC of "", the length of CHR$ 0, and the THROW
\ codes of LEFT$ with -1, MID$ from 0, CHR$ 256 and a join longer than 255 characters.
\ pkforth --float bcd
\ expect mem 7B00 0341424302454604434445460241420A4142434445464748494A01300B312E343134323133353632072D312E452031320500410000000000F5FFF5FFF5FFC3FB
CREATE OUT 0 ,
: PUT ( c-addr u -- ) DUP OUT @ C! OUT @ 1+ SWAP MOVE  OUT @ DUP C@ + 1+ OUT ! ;
: W ( n -- ) OUT @ !  OUT @ 2 + OUT ! ;
: E1  S" ABC" -1 LEFT$ ;
: E2  S" ABC" 0 1 MID$ ;
: E3  256 CHR$ ;
: E4  S" ABCDEFGHIJ" BEGIN 2DUP S+ AGAIN ;
: MAIN  PAD OUT !
  S" ABCDEF" 3 LEFT$ PUT  S" ABCDEF" 2 RIGHT$ PUT  S" ABCDEF" 3 9 MID$ PUT
  S" A" S" B" S+ PUT
  S" AB" S" C" S+  S" D" S" E" S+ S" F" S+  S+  S" G" S" HI" S+ S" J" S" " S+ S+ S+ PUT
  48 CHR$ PUT  2E FSQRT STR$ PUT  -1E12 STR$ PUT
  S" HELLO" LEN W  S" A" ASC W  S" " ASC W  0 CHR$ NIP W
  ['] E1 CATCH W  ['] E2 CATCH W  ['] E3 CATCH W  ['] E4 CATCH W ;
