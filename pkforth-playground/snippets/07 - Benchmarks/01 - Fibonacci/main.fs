\ The Fibonacci numbers, computed the slow way: 21,891 calls for the 20th.

: FIB ( n -- f )
  DUP 2 < IF EXIT THEN
  DUP 1- RECURSE  SWAP 2 - RECURSE  + ;

: MAIN ( -- )  20 FIB . CR ;
