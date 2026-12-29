\ The PC-G850VS words written in Forth (lib/targets/g850/prelude.fs): with --target z80 the error says
\ where they are, instead of "undefined word".
\ pkforth --target z80
\ error KEY is only available with --target g850
\ error ACCEPT is only available with --target g850
\ error EDIT is only available with --target g850
\ error undefined word NOSUCHWORD
: MAIN  KEY DROP PAD 10 ACCEPT DROP PAD 10 0 0 0 EDIT 2DROP NOSUCHWORD ;
\ error LINE is only available with --target g850
\ error CIRCLE is only available with --target g850
\ error OPEN-FILE is only available with --target g850
\ error R/O is only available with --target g850
\ error SIO-BAUD is only available with --target g850
\ error PRT-TYPE is only available with --target g850
: MAIN2  1 2 3 4 LINE 1 2 3 CIRCLE S" A" R/O OPEN-FILE 9600 SIO-BAUD S" X" PRT-TYPE ;
\ error LEFT$ is only available with --target g850
\ error S+ is only available with --target g850
\ error CHR$ is only available with --target g850
: MAIN3  S" AB" 1 LEFT$ 65 CHR$ S+ TYPE ;
\ error HEX$ is only available with --float bcd (--target g850)
\ error FSIN is only available with --float bcd (--target g850 or pc1500)
\ error INKEY$ is only available with --target g850
: MAIN4  HEX$ TYPE 1E FSIN F. INKEY$ TYPE ;
