\ Floating point (IEEE 754 binary32): literals, arithmetic, F., rounding, conversions,
\ comparisons. FROUND rounds ties to even: 2.5E FROUND is 2. Each line fits the PC-G850's
\ 24 columns. Infinities, NaN, -0, F>D's error and REPRESENT: float_err.fs.
\ floats f32 f32-stack
\ expect text 0 ".3333333 1.5 -2.5E-3"
\ expect text 1 "1.E7 1.234568E7 0. .5"
\ expect text 2 "100. 2. -2. 4. -3. -2."
\ expect text 3 "2. 3. -3. 7 -8"
\ expect text 4 "123456792 -1 0 -1 0 0"
\ expect text 5 "-1 -1 3. -4. .6666667"
: L0 1E 3E F/ F. 1.5E F. -2.5e-3 F. ;
: L1 CR 1E7 F. 12345678E F. 0E F. 0.5E F. ;
: L2 CR 100 S>F F. 2.5E FROUND F. -2.5E FROUND F. 3.5E FROUND F. -2.5E FLOOR F. -2.5E FTRUNC F. ;
: L3 CR 1.5E 0.5E F+ F. 4.5E 1.5E F- F. -1.5E 2E F* F. 7.9E F>S . -7.9E FLOOR F>S . ;
: L4 CR 123456789. D>F F>D D. 1E 2E F< . 2E 1E F< . -2E -1E F< . 1E 1E F< . 2E 3E F= . ;
: L5 CR 0E F0= . -1E F0< . 3E -4E FMAX F. 3E -4E FMIN F. 2E 3E F/ F. ;
: MAIN L0 L1 L2 L3 L4 L5 ;
