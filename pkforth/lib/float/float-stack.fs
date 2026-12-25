\ float-stack.fs - --float f32-stack and f64-stack: the floats of --float f32 (IEEE 754 single
\ precision, lib/prelude.fs) or f64 (double precision, lib/float/f64.fs) on a float stack of
\ their own, (FSTACK#) numbers (--fstack). Compiled after those words: each word below calls
\ the data-stack word of the same name (the one defined before it, since a word is hidden
\ until its ;), between (F>) and (>F), which move floats between the two stacks. A float is
\ 1 FLOATS bytes there too (2 or 4 cells). The compiler's float literals, FCONSTANT and
\ FLITERAL push with (>F) too. Nothing checks the float stack's depth.

(FSTACK#) FLOATS BUFFER: (FSTACK)
(FSTACK) (FSTACK#) FLOATS + VALUE (FSP)         \ the top float; the stack grows down
: (>F) ( r -- ) ( F: -- r ) (FSP) [ 1 FLOATS ] LITERAL - DUP TO (FSP) F! ;
: (F>) ( -- r ) ( F: r -- ) (FSP) DUP [ 1 FLOATS ] LITERAL + TO (FSP) F@ ;
: (F2>) ( -- r1 r2 ) ( F: r1 r2 -- )
  (FSP) DUP [ 2 FLOATS ] LITERAL + TO (FSP) DUP >R FLOAT+ F@ R> F@ ;

: F+ ( F: r1 r2 -- r3 ) (F2>) F+ (>F) ;
: F- ( F: r1 r2 -- r3 ) (F2>) F- (>F) ;
: F* ( F: r1 r2 -- r3 ) (F2>) F* (>F) ;
: F/ ( F: r1 r2 -- r3 ) (F2>) F/ (>F) ;
: FNEGATE ( F: r1 -- r2 ) (F>) FNEGATE (>F) ;
: FABS ( F: r1 -- r2 ) (F>) FABS (>F) ;
: FTRUNC ( F: r1 -- r2 ) (F>) FTRUNC (>F) ;
: FLOOR ( F: r1 -- r2 ) (F>) FLOOR (>F) ;
: FROUND ( F: r1 -- r2 ) (F>) FROUND (>F) ;
: FMAX ( F: r1 r2 -- r3 ) (F2>) FMAX (>F) ;
: FMIN ( F: r1 r2 -- r3 ) (F2>) FMIN (>F) ;
: F= ( -- flag ) ( F: r1 r2 -- ) (F2>) F= ;
: F<> ( -- flag ) ( F: r1 r2 -- ) (F2>) F<> ;
: F< ( -- flag ) ( F: r1 r2 -- ) (F2>) F< ;
: F> ( -- flag ) ( F: r1 r2 -- ) (F2>) F> ;
: F<= ( -- flag ) ( F: r1 r2 -- ) (F2>) F<= ;
: F>= ( -- flag ) ( F: r1 r2 -- ) (F2>) F>= ;
: F0= ( -- flag ) ( F: r -- ) (F>) F0= ;
: F0< ( -- flag ) ( F: r -- ) (F>) F0< ;
: S>F ( n -- ) ( F: -- r ) S>F (>F) ;
: D>F ( d -- ) ( F: -- r ) D>F (>F) ;
: F>S ( -- n ) ( F: r -- ) (F>) F>S ;
: F>D ( -- d ) ( F: r -- ) (F>) F>D ;
: >FLOAT ( c-addr u -- flag ) ( F: -- r | ) >FLOAT DUP IF >R (>F) R> THEN ;
: REPRESENT ( c-addr u -- n flag1 flag2 ) ( F: r -- ) 2>R (F>) 2R> REPRESENT ;
: F. ( F: r -- ) (F>) F. ;

: FDUP ( F: r -- r r ) (FSP) F@ (>F) ;
: FDROP ( F: r -- ) (FSP) FLOAT+ TO (FSP) ;
: FSWAP ( F: r1 r2 -- r2 r1 ) (F2>) (>F) (>F) ;
: FOVER ( F: r1 r2 -- r1 r2 r1 ) (FSP) FLOAT+ F@ (>F) ;
: FROT ( F: r1 r2 r3 -- r2 r3 r1 ) (F>) (F>) (F>) FROT FROT (>F) (>F) (>F) ;
: FNIP ( F: r1 r2 -- r2 ) (F>) FDROP (>F) ;
: FTUCK ( F: r1 r2 -- r2 r1 r2 ) FSWAP FOVER ;
: FDEPTH ( -- +n ) (FSTACK) (FSTACK#) FLOATS + (FSP) - [ 1 FLOATS ] LITERAL / ;
: F@ ( a-addr -- ) ( F: -- r ) F@ (>F) ;
: F! ( a-addr -- ) ( F: r -- ) >R (F>) R> F! ;
