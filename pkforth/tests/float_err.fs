\ Floating point: >FLOAT, exceptions (-43 out of range, -42 divide by zero, -11 F>D),
\ REPRESENT and PRECISION. The operands come from a variable, so the errors happen at run time.
\ floats
\ expect text 0 "-1 1.5 0 0 -43 -42"
\ expect text 1 "-11 -43"
\ expect text 2 "-1 0 1 1500000"
\ expect text 3 "-1 -1 -2 2500000"
\ expect text 4 ".333333349228"
CREATE BUF 12 ALLOT
2VARIABLE BIG 3.4E38 BIG 2!
: L0 S" 1.5" >FLOAT . F. S" abc" >FLOAT . 1E9 FABS 1E9 F/ FNEGATE FNEGATE FTRUNC F0< .
  BIG 2@ 10E ['] F* CATCH . 2DROP 2DROP 1E 0E ['] F/ CATCH . 2DROP 2DROP ;
: L1 CR 1E10 ['] F>D CATCH . 2DROP BIG 2@ 2DUP ['] F+ CATCH . 2DROP 2DROP ;
: L2 CR 1.5E BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L3 CR -2.5E-3 BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L4 CR 12 TO PRECISION 1E 3E F/ F. 7 TO PRECISION ;
: MAIN L0 L1 L2 L3 L4 ;
