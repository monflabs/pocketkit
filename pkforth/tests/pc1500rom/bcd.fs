\ BASIC's numbers on the float stack: literals, the operators, the functions, the angle unit, the
\ comparisons, S>F F>S, VAL and STR$, the stack words, and the words that this ROM has no routine for.
\ The data stack is untouched (the 7 of L5). F. rounds to PRECISION; STR$ cuts after the tenth
\ digit, as BASIC's does (2^10 is 1023.99999999 before it is rounded).
\ pkforth --float bcd
\ expect text 0 "3.375 3.333333333 1024."
\ expect text 1 "1.414213562 -1E-11"
\ expect text 2 "-1234. 32767. -32768."
\ expect text 3 "-3. -2 .5 1. 1."
\ expect text 4 "-1 0 0 -1 -1 -1 0 -1"
\ expect text 5 "12.5 0. 7 -1.5E-20"
\ expect text 6 "1023.999999 0.5 -2.5E 50"
\ expect text 7 "-2. 2. 3. 120. 27. .5"
\ expect text 8 "1. 0. .761594156 1. 2."
\ expect text 9 "2. 100. 2.30259 12.5 12.3"
\ expect text 10 "-1. 0. 1. 1.23"
: L0  1.5E 2.25E F* F.  10E 3E F/ F.  2E 10E F** F. ;
: L1  2E FSQRT F.  1E 3E F/ 3E F* 1E F- STR$ TYPE ;
: L2  -1234 S>F F.  32767 S>F F.  -32768 S>F F. ;
: L3  -2.7E FDUP FLOOR F. F>S .  30E FSIN F.  RADIAN 0E FCOS F.  GRAD 100E FSIN F.  DEGREE ;
: L4  1E 2E F< .  1E 2E F> .  FPI 3.141592654E F= .  -0E F0= .  -1E-99 F0< .
  -1E -2E F> .  -2E -1E F>= .  1E-50 1E50 F<> . ;
: L5  7 S" 12.5" VAL F.  S" AB" VAL F. .  S" -1.5E-20" VAL F. ;
: L6  2E 10E F** STR$ TYPE SPACE 0.5E STR$ TYPE SPACE -2.5E50 STR$ TYPE ;
: L7  -17E 5E FMOD F.  17E -5E FMOD F.  9E FSQRT F.  5E FFACT F.  3E FCUB F.  2E FRCP F. ;
: L8  0E FCOSH F.  0E FSINH F.  1E FTANH F.  1E FASINH FSINH F.  2E FACOSH FCOSH F. ;
: L9  8E FCUR F.  2E FALOG F.  6 SET-PRECISION 10E FLN F. 10 SET-PRECISION  12.30E FDEG F.
  12.5E FDMS F. ;
: L10 -5E FSGN F.  0E FSGN F.  5E FSGN F.  1E 2.3E-1 F+ F. ;
: MAIN  L0 CR L1 CR L2 CR L3 CR L4 CR L5 CR L6 CR L7 CR L8 CR L9 CR L10 ;
