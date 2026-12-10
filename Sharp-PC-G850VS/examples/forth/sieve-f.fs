\ SIEVE-F: the sieve of Eratosthenes with every number a float, the primes below 1000.
\ The same program as sieve.fs (16-bit integers) and sieve-b.fs (BASIC's decimal numbers), line for
\ line, with the same screens, to compare what the kind of number costs: here the counters, the
\ limits and the flags are IEEE single-precision floats (4 bytes), computed by pkforth's float
\ library. Only the address of a flag is an integer, as an array index is in BASIC.
\ Shows: floats on the data stack (2VARIABLE 2@ 2!, F+ F* F- F< F0=, F>S), a table of floats,
\ BEGIN WHILE REPEAT loops in place of DO (whose index is an integer).
\
\ expect text 0 "168 PRIMES BELOW 1000"
\ expect text 1 "THE LARGEST: 997"

\ The variables of sieve.bas, as floats; II and JJ for I and J, which are words of DO loops
2VARIABLE N  2VARIABLE II  2VARIABLE JJ  2VARIABLE L  2VARIABLE C  2VARIABLE P
CREATE FLAGS  1000 4 * ALLOT              \ 1000 flags, a float each: 1E once crossed out
: FLAG ( r -- addr )  F>S 4 * FLAGS + ;   \ the flag of the number r
: .F ( r -- )  F>S 0 .R ;

: MAIN
  1000E N 2!
  PAGE ." SIEVE OF ERATOSTHENES" CR ." PRIMES BELOW " N 2@ .F CR ." PLEASE WAIT..."
  FLAGS 1000 4 * 0 FILL                   \ all 0E (a float 0 is 4 zero bytes)
  2E II 2!
  BEGIN II 2@ 2DUP F* N 2@ F< WHILE       \ while I*I < N: I = 2 to 31
    II 2@ FLAG 2@ F0= IF
      0 4 AT-XY ." MULTIPLES OF " II 2@ .F ."   "
      II 2@ 2DUP F* JJ 2!  N 2@ 1E F- L 2!               \ J = I*I to N-1, step I
      BEGIN L 2@ JJ 2@ F< 0= WHILE           \ J <= L
        1E JJ 2@ FLAG 2!  JJ 2@ II 2@ F+ JJ 2!
      REPEAT
    THEN
    II 2@ 1E F+ II 2!
  REPEAT
  0 4 AT-XY ." COUNTING THEM...  "
  0E C 2!  2E II 2!                                     \ I = 2 to N-1 (L)
  BEGIN L 2@ II 2@ F< 0= WHILE
    II 2@ FLAG 2@ F0= IF  C 2@ 1E F+ C 2!  II 2@ P 2!  THEN
    II 2@ 1E F+ II 2!
  REPEAT
  PAGE C 2@ .F ."  PRIMES BELOW " N 2@ .F CR
  ." THE LARGEST: " P 2@ .F CR ;
