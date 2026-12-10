\ SIEVE: the primes below 1000, by the sieve of Eratosthenes: a table of flags, where each prime
\ crosses out its multiples from its square on. Prints how many primes there are and the largest.
\ It is examples/basic/sieve.bas line for line, with the same screens, to compare the two: on the
\ machine, BASIC takes about 30 s, this compiled Forth a small fraction of a second. sieve-f.fs
\ and sieve-b.fs are the same program with floats and with BASIC's numbers.
\ One difference: BASIC's array index stops at 255, so sieve.bas keeps its flags in 10 rows of 100;
\ here they are a plain table of 1000 bytes.
\ Shows: a byte table (CREATE ALLOT, C@ C!, FILL), nested DO loops with ?DO, +LOOP and J, AT-XY.
\
\ expect text 0 "168 PRIMES BELOW 1000"
\ expect text 1 "THE LARGEST: 997"

1000 CONSTANT N
CREATE F  N ALLOT                         \ F + k holds 1 once k is crossed out (not a prime)
VARIABLE P                                \ the largest prime found

: MAIN
  PAGE ." SIEVE OF ERATOSTHENES" CR ." PRIMES BELOW " N 0 .R CR ." PLEASE WAIT..."
  F N 0 FILL
  32 2 DO                                 \ I = 2 to 31, the square root of 1000
    I F + C@ 0= IF
      0 4 AT-XY ." MULTIPLES OF " I 0 .R ."   "
      N I DUP * ?DO  1 I F + C!  J +LOOP   \ J = I*I to N-1, step I
    THEN
  LOOP
  0 4 AT-XY ." COUNTING THEM...  "
  0  N 2 DO  I F + C@ 0= IF 1+ I P ! THEN  LOOP
  PAGE 0 .R ."  PRIMES BELOW " N 0 .R CR
  ." THE LARGEST: " P @ 0 .R CR ;
