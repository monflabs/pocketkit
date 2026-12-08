\ BASIC's variables and arrays (DIM, BERASE, BCLEAR, B@ and B! of AB$ and C()): with
\ --target z80, the error names the parsing word, once per use.
\ pkforth --target z80
\ error DIM is only available with --target g850
\ error BERASE is only available with --target g850
\ error BCLEAR is only available with --target g850
\ error B@ is only available with --target g850
\ error B! is only available with --target g850
: MAIN  3 DIM C() BERASE C() BCLEAR 2 B@ C() TYPE S" X" B! AB$ ;
