\ Execution tokens: tables of xts (including primitives and constants), EXECUTE, DEFER.
\ expect text 0 "7 -1 12 42 HI"
\ expect text 1 "-256 0 9"
CREATE OPS ' + , ' - , ' * ,
42 CONSTANT K
: HI ." HI" ;
: APPLY ( a b i -- n ) CELLS OPS + @ EXECUTE ;
DEFER NOTSET
: TRYIT ['] NOTSET CATCH ;
: MAIN 3 4 0 APPLY . 3 4 1 APPLY . 3 4 2 APPLY . ['] K EXECUTE . ['] HI EXECUTE
  CR TRYIT . 2 ['] DUP CATCH . 2DROP 3 ['] DUP EXECUTE * . ;
