\ The float words of every --float format, on numbers whose results are the same in each (with
\ float_words2.fs): the arithmetic, the float stack's words, memory (FVARIABLE F, F@ F! FLOAT+),
\ FCONSTANT and FLITERAL, the comparisons and the conversions. check.py runs them with --float
\ f32, f32-stack, f64 and f64-stack, and on the PC-G850VS's ROM with --float bcd and f64.
\ floats
\ expect text 0 "3.75 -.75 3.375 .6 2.5"
\ expect text 1 "1.25 1. 2. 3. .5 1.5"
\ expect text 2 "1. 3. 2. 1. 2. 1. 0"
\ expect text 3 "1. 2. 2. 2. 1. 2. 2"
\ expect text 4 "-1 0 -1 -1 -1 0 -1 -1"
\ expect text 5 "-5. 100000. 7 -7"
FVARIABLE V  2.5E V F!
1.25E FCONSTANT C
3E FCONSTANT THREE
CREATE T  1E F, 2E F,
: L0  1.5E 2.25E F+ F.  1.5E 2.25E F- F.  1.5E 2.25E F* F.  1.5E 2.5E F/ F.  V F@ F. ;
: L1  C F.  T F@ F.  T FLOAT+ F@ F.  THREE F.  [ 0.5E ] FLITERAL F.  1.5E V F! V F@ F. ;
: L2  1E 2E 3E FROT F. F. F.  1E 2E FOVER F. F. F.  FDEPTH . ;
: L3  1E 2E FSWAP F. F.  1E 2E FNIP F.  1E 2E FTUCK F. F. F.  1E 2E FDEPTH . FDROP FDROP ;
: L4  1E 2E F< .  1E 2E F> .  2E 2E F= .  1E 2E F<> .  2E 2E F<= .  1E 2E F>= .
  0E F0= .  -1E F0< . ;
: L5  -5 S>F F.  100000. D>F F.  7.9E F>S .  -7.9E F>D D. ;
: MAIN  7 SET-PRECISION  L0 CR L1 CR L2 CR L3 CR L4 CR L5 ;
