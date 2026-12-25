\ BASIC's numbers on the float stack: literals, the operators (through BASIC's own APPLYOP), the
\ functions, the angle unit, comparisons (rounded to 10 digits, as BASIC), S>F F>S, VAL, the
\ stack words, and F. printing. The data stack is untouched (the 7 of L5).
\ bfuzz.py checks the same words against BASIC's EVAL on random expressions.
\ pkforth --float bcd
\ expect text 0 "3.375 3.333333333 1024."
\ expect text 1 "1.414213562 0. -2."
\ expect text 2 "-1234. 32767. -32768."
\ expect text 3 "-3. -2 .5 1."
\ expect text 4 "-1 0 -1 -1 -1"
\ expect text 5 "12.5 62. 7"
: L0  1.5E 2.25E F* F.  10E 3E F/ F.  2E 10E F** F. ;
: L1  2E FSQRT F.  1E 3E F/ 3E F* 1E F- F.  -17E 5E FMOD F. ;
: L2  -1234 S>F F.  32767 S>F F.  -32768 S>F F. ;
: L3  -2.7E FDUP FLOOR F. F>S .  DEGREE 30E FSIN F.  RADIAN 0E FCOS F. ;
: L4  1E 2E F< .  1E 2E F> .  FPI 3.141592654E F= .  -0E F0= .  -1E-99 F0< . ;
: L5  7 S" 12.5" VAL F.  S" &H1F" VAL FDUP FOVER F+ FSWAP FDROP F. . ;
: MAIN  PAGE L0 CR L1 CR L2 CR L3 CR L4 CR L5 ;
