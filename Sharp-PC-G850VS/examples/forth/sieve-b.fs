\ SIEVE-B: the sieve of Eratosthenes with BASIC's numbers and array, the primes below 1000: it is
\ sieve.bas compiled. The same program as sieve.fs (16-bit integers) and sieve-f.fs
\ (floats), line for line, with the same screens. Every number is a BASIC number (10-digit decimal,
\ 8 bytes), computed by the ROM's arithmetic as in sieve.bas; the variables are BASIC's N I J L C P,
\ and the flags its array F(9,99), 10 rows of 100 as in sieve.bas, since an index stops at 255. So
\ the difference from sieve.bas is only that no interpreter reads the lines.
\ Shows: BASIC's numbers (B# B+ B- B* B/ BINT BSQR B<= B0=, B>S B>STR), its variables and arrays
\ (BCLEAR DIM B@ B!), BEGIN WHILE REPEAT loops.
\ BCLEAR clears BASIC's variables and arrays, as RUN does in BASIC.
\
\ expect text 0 "168 PRIMES BELOW 1000"
\ expect text 1 "THE LARGEST: 997"

\ The row and column of a number in F(,): R=INT(J/100), then J-R*100, as sieve.bas computes them
: ROWCOL ( -- row col ) ( B: r -- )
  BDUP B# 100 B/ BINT BDUP B>S  B# 100 B* B- B>S ;
: .B ( B: r -- )  B>STR TYPE ;

: MAIN
  BCLEAR  B# 1000 B! N  9 99 DIM F(,)
  PAGE ." SIEVE OF ERATOSTHENES" CR ." PRIMES BELOW " B@ N .B CR ." PLEASE WAIT..."
  B# 2 B! I  B@ N BSQR B! L                             \ I = 2 to SQR N
  BEGIN B@ I B@ L B<= WHILE
    B@ I ROWCOL B@ F(,) B0= IF
      0 4 AT-XY ." MULTIPLES OF " B@ I .B ."   "
      B@ I BDUP B* B! J  B@ N B# 1 B- B! K              \ J = I*I to N-1 (K), step I
      BEGIN B@ J B@ K B<= WHILE
        B# 1 B@ J ROWCOL B! F(,)  B@ J B@ I B+ B! J
      REPEAT
    THEN
    B@ I B# 1 B+ B! I
  REPEAT
  0 4 AT-XY ." COUNTING THEM...  "
  B# 0 B! C  B# 2 B! I                                  \ I = 2 to N-1 (K)
  BEGIN B@ I B@ K B<= WHILE
    B@ I ROWCOL B@ F(,) B0= IF  B@ C B# 1 B+ B! C  B@ I B! P  THEN
    B@ I B# 1 B+ B! I
  REPEAT
  PAGE B@ C .B ."  PRIMES BELOW " B@ N .B CR
  ." THE LARGEST: " B@ P .B CR ;
