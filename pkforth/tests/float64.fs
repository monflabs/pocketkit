\ Floating point with --float f64 and f64-stack (IEEE 754 binary64): literals, arithmetic, F.
\ (16 digits unless changed), rounding, conversions, comparisons. FROUND rounds ties to even.
\ Each line fits the PC-G850's 24 columns. The special values: float64_err.fs.
\ floats f64 f64-stack
\ expect text 0 ".3333333333333333 1.5"
\ expect text 1 "-2.5E-3 1.E300"
\ expect text 2 "10000000. 12345678. .3"
\ expect text 3 ".30000000000000004"
\ expect text 4 "2. -2. 4. -3. -2. 3."
\ expect text 5 "2147483647 -1 0 -1 0 0"
: L0 1E 3E F/ F. 1.5E F. ;
: L1 CR -2.5e-3 F. 1E300 F. ;
: L2 CR 1E7 F. 12345678E F. 0.1E 0.2E F+ F. ;
: L3 CR 17 SET-PRECISION 0.1E 0.2E F+ F. 16 SET-PRECISION ;
: L4 CR 2.5E FROUND F. -2.5E FROUND F. 3.5E FROUND F. -2.5E FLOOR F. -2.5E FTRUNC F.
  4.5E 1.5E F- F. ;
: L5 CR 2147483647. D>F F>D D. 1E 2E F< . 2E 1E F< . -2E -1E F< . 1E 1E F< . 2E 3E F= . ;
: MAIN L0 L1 L2 L3 L4 L5 ;
