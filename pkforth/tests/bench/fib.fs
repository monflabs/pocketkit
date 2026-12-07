\ fib.fs - doubly recursive Fibonacci: calls and returns.
\ expect 6765

: FIB ( n -- f ) DUP 2 < IF EXIT THEN DUP 1- RECURSE SWAP 2 - RECURSE + ;

: BENCH ( -- n ) 20 FIB ;
