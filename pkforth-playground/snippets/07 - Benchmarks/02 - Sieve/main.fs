\ The primes from 3 to 16383, with the sieve of Eratosthenes (BYTE magazine, 1981).

8190 CONSTANT SIZE
CREATE FLAGS SIZE ALLOT                 \ one byte for each odd number from 3

: SIEVE ( -- n )
  FLAGS SIZE 1 FILL
  0 SIZE 0 DO
    FLAGS I + C@ IF
      I 2* 3 +  DUP I +                 ( count prime index )
      BEGIN DUP SIZE < WHILE
        0 OVER FLAGS + C!  OVER +       \ cross out its multiples
      REPEAT
      2DROP 1+
    THEN
  LOOP ;

: MAIN ( -- )  SIEVE . ." primes" CR ;
