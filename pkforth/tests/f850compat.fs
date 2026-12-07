\ f850compat.fs - words that pkforth provides and Forth850 does not, defined in Forth850
\ (tests/f850.py) so that the same programs run on both. Forth 2012 definitions.
: 0<> 0= 0= ;
: 0> 0 > ;
: D2* 2DUP D+ ;
: D2/ DUP 1 AND >R 2/ SWAP 1 RSHIFT R> IF $8000 OR THEN SWAP ;
: ALIGN ;
: ALIGNED ;
