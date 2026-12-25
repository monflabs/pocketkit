\ SIEVE-B: the sieve of Eratosthenes with BASIC's numbers and array, the primes below 1000: it is
\ sieve.bas compiled. The same program as sieve.fs (16-bit integers) and sieve-f.fs
\ (floats), line for line, with the same screens. Every number is a BASIC number (10-digit decimal,
\ 8 bytes), computed by the ROM's arithmetic as in sieve.bas; the variables are BASIC's N I J L C P,
\ and the flags its array F(9,99), 10 rows of 100 as in sieve.bas, since an index stops at 255. So
\ the difference from sieve.bas is only that no interpreter reads the lines.
\ Shows: BASIC's numbers as pkforth's floats (--float bcd: F+ F- F* F/ FLOOR FSQRT F<= F0=, F>S
\ STR$), its variables and arrays
\ (BCLEAR DIM B@ B!), BEGIN WHILE REPEAT loops.
\ BCLEAR clears BASIC's variables and arrays, as RUN does in BASIC.
\ pkforth --float bcd
\
\ expect text 0 "168 PRIMES BELOW 1000"
\ expect text 1 "THE LARGEST: 997"

\ The row and column of a number in F(,): R=INT(J/100), then J-R*100, as sieve.bas computes them
: ROWCOL ( -- row col ) ( F: r -- )
  FDUP 100E F/ FLOOR FDUP F>S  100E F* F- F>S ;
: .F ( F: r -- )  STR$ TYPE ;

: MAIN
  BCLEAR  1000E B! N  9 99 DIM F(,)
  PAGE ." SIEVE OF ERATOSTHENES" CR ." PRIMES BELOW " B@ N .F CR ." PLEASE WAIT..."
  2E B! I  B@ N FSQRT B! L                             \ I = 2 to SQR N
  BEGIN B@ I B@ L F<= WHILE
    B@ I ROWCOL B@ F(,) F0= IF
      0 4 AT-XY ." MULTIPLES OF " B@ I .F ."   "
      B@ I FDUP F* B! J  B@ N 1E F- B! K              \ J = I*I to N-1 (K), step I
      BEGIN B@ J B@ K F<= WHILE
        1E B@ J ROWCOL B! F(,)  B@ J B@ I F+ B! J
      REPEAT
    THEN
    B@ I 1E F+ B! I
  REPEAT
  0 4 AT-XY ." COUNTING THEM...  "
  0E B! C  2E B! I                                  \ I = 2 to N-1 (K)
  BEGIN B@ I B@ K F<= WHILE
    B@ I ROWCOL B@ F(,) F0= IF  B@ C 1E F+ B! C  B@ I B! P  THEN
    B@ I 1E F+ B! I
  REPEAT
  PAGE B@ C .F ."  PRIMES BELOW " B@ N .F CR
  ." THE LARGEST: " B@ P .F CR ;
