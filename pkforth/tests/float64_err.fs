\ --float f64: IEEE 754's special values (no exception: infinities, NaN and -0 instead), F>D's
\ exception (-11), >FLOAT's limits, REPRESENT, subnormal numbers. The operands come from
\ variables, so the results are computed at run time. With f64-stack, the float that F>D
\ took off the float stack is not put back when it throws: the FDROPs here are for f64.
\ floats f64
\ expect text 0 "-1 1.5 0 0 inf -inf nan"
\ expect text 1 "-11 -11 -0. 0 -1 0 0 -1"
\ expect text 2 "-1 0 1 1500000"
\ expect text 3 "-1 -1 -2 2500000"
\ expect text 4 ".33333333333333331 -1 0"
\ expect text 5 "0 4.94E-324 0 -1 -1"
CREATE BUF 12 ALLOT
FVARIABLE BIG 1.7E308 BIG F!
FVARIABLE ZERO 0E ZERO F!
: NAN ( -- r ) ZERO F@ FDUP F/ ;
: L0 S" 1.5" >FLOAT . F. S" abc" >FLOAT . 1E9 FABS 1E9 F/ FNEGATE FNEGATE FTRUNC F0< .
  BIG F@ 10E F* F. 1E FNEGATE ZERO F@ F/ F. NAN F. ;
: L1 CR 1E30 ['] F>D CATCH . FDROP NAN ['] F>D CATCH . FDROP ZERO F@ FNEGATE F.
  NAN NAN F= . ZERO F@ FDUP FNEGATE F= . NAN 1E F< . 1E NAN F< . -0.5E FROUND FNEGATE F0= . ;
: L2 CR 1.5E BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L3 CR -2.5E-3 BUF 7 REPRESENT . . . BUF 7 TYPE ;
: L4 CR 17 SET-PRECISION 1E 3E F/ F. 16 SET-PRECISION
  S" 1E308" >FLOAT . FDROP S" 1E309" >FLOAT . ;
: L5 CR BIG F@ FDUP F+ F.FINITE? . 3 SET-PRECISION 5E-324 F. 16 SET-PRECISION
  5E-324 2E F/ F0= 0= . NAN F.NAN? . 1E F.FINITE? . ;
: MAIN L0 L1 L2 L3 L4 L5 ;
