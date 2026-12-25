\ Floating point: IEEE 754's special values (no exception: infinities, NaN and -0 instead),
\ F>D's exception (-11), >FLOAT and REPRESENT. The operands come from variables, so the
\ results are computed at run time.
\ floats
\ pkforth --float f32
\ expect text 0 "-1 1.5 0 0 inf -inf nan"
\ expect text 1 "-11 -11 -0. 0 -1 0 0 -1"
\ expect text 2 "-1 0 1 1500000"
\ expect text 3 "-1 -1 -2 2500000"
\ expect text 4 ".333333343 -1 0 0 inf"
\ expect text 5 "1.401298E-45 0 0 -1 0"
CREATE BUF 12 ALLOT
2VARIABLE BIG 3.4E38 BIG 2!
2VARIABLE ZERO 0E ZERO 2!
: NAN ( -- r ) ZERO 2@ 2DUP F/ ;
: L0 S" 1.5" >FLOAT . F. S" abc" >FLOAT . 1E9 FABS 1E9 F/ FNEGATE FNEGATE FTRUNC F0< .
  BIG 2@ 10E F* F. 1E FNEGATE ZERO 2@ F/ F. NAN F. ;
: L1 CR 1E30 ['] F>D CATCH . 2DROP NAN ['] F>D CATCH . 2DROP ZERO 2@ FNEGATE F.
  NAN NAN F= . ZERO 2@ 2DUP FNEGATE F= . NAN 1E F< . 1E NAN F< . -0.5E FROUND FNEGATE F0= . ;
: L2 CR 1.5E BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L3 CR -2.5E-3 BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L4 CR 12 TO PRECISION 1E 3E F/ F. 7 TO PRECISION
  S" 1E38" >FLOAT . 2DROP S" 1E39" >FLOAT . BIG 2@ BIG 2@ F+ F.FINITE? . BIG 2@ 2DUP F+ F. ;
: L5 CR 1E-45 F. 1E-46 F0< . 1E-46 F0= 0= . NAN F.NAN? . NAN F.FINITE? . ;
: MAIN L0 L1 L2 L3 L4 L5 ;
