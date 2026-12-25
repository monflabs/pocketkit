\ The float words of every --float format (see float_words.fs): rounding, FMAX FMIN, >FLOAT,
\ REPRESENT, F. and SET-PRECISION.
\ floats
\ expect text 0 "2. 4. -2. -3. -1.5 2.5"
\ expect text 1 "2. 1. -1 1.5 0"
\ expect text 2 "-1 -1 4 1234500"
\ expect text 3 ".667 1.E7 1.234568E7"
\ expect text 4 ".3333333 -.25 1.E-5"
\ expect text 5 "-1 2.5E-3 150."
: L0  2.5E FROUND F.  3.5E FROUND F.  -2.7E FTRUNC F.  -2.3E FLOOR F.  1.5E FNEGATE F.
  -2.5E FABS F. ;
: L1  1E 2E FMAX F.  1E 2E FMIN F.  S" 1.5" >FLOAT . F.  S" abc" >FLOAT . ;
: L2  -1234.5E PAD 7 REPRESENT . . .  PAD 7 TYPE ;
: L3  3 SET-PRECISION 2E 3E F/ F.  7 SET-PRECISION  1E7 F.  12345678E F. ;
: L4  1E 3E F/ F.  -0.25E F.  1E-5 F. ;
: L5  S" 2.5e-3" >FLOAT . F.  S" 1.5D2" >FLOAT DROP F. ;
: MAIN  7 SET-PRECISION  L0 CR L1 CR L2 CR L3 CR L4 CR L5 ;
