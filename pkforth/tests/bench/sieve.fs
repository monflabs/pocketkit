\ sieve.fs - the BYTE sieve of Eratosthenes (Gilbreath, 1981): primes among the odd
\ numbers 3 .. 16383, one pass over 8190 flags.
\ expect 1899

8190 CONSTANT SIZE
CREATE FLAGS SIZE ALLOT

: BENCH ( -- n )
  FLAGS SIZE 1 FILL
  0 SIZE 0 DO
    FLAGS I + C@ IF
      I 2* 3 + DUP I +
      BEGIN DUP SIZE < WHILE
        0 OVER FLAGS + C!  OVER +
      REPEAT
      2DROP 1+
    THEN
  LOOP ;
