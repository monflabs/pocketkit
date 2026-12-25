\ f32-stack.fs - --float f32-stack: the floats of --float f32 (IEEE 754 single precision,
\ lib/prelude.fs) on a float stack of their own, (FSTACK#) numbers (--fstack) of two cells.
\ Compiled after the preludes: each word below calls the f32 word of the same name (the one
\ defined before it, since a word is hidden until its ;), between (F>) and (>F), which move
\ floats between the two stacks. The compiler's float literals, FCONSTANT and FLITERAL push
\ with (>F) too. Nothing checks the float stack's depth.

(FSTACK#) 2* CELLS BUFFER: (FSTACK)
(FSTACK) (FSTACK#) 2* CELLS + VALUE (FSP)        \ the top float; the stack grows down
: (>F) ( r -- ) ( F: -- r ) (FSP) [ 2 CELLS ] LITERAL - DUP TO (FSP) 2! ;
: (F>) ( -- r ) ( F: r -- ) (FSP) DUP [ 2 CELLS ] LITERAL + TO (FSP) 2@ ;
: (F2>) ( -- r1 r2 ) ( F: r1 r2 -- )
  (FSP) DUP [ 4 CELLS ] LITERAL + TO (FSP) DUP [ 2 CELLS ] LITERAL + 2@ ROT 2@ ;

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
: REPRESENT ( c-addr u -- n flag1 flag2 ) ( F: r -- ) (F>) 2SWAP REPRESENT ;
: F. ( F: r -- ) (F>) F. ;

: FDUP ( F: r -- r r ) (FSP) 2@ (>F) ;
: FDROP ( F: r -- ) (FSP) [ 2 CELLS ] LITERAL + TO (FSP) ;
: FSWAP ( F: r1 r2 -- r2 r1 ) (F2>) (>F) (>F) ;
: FOVER ( F: r1 r2 -- r1 r2 r1 ) (FSP) [ 2 CELLS ] LITERAL + 2@ (>F) ;
: FROT ( F: r1 r2 r3 -- r2 r3 r1 ) (F>) (F>) (F>) 2>R (>F) (>F) 2R> (>F) ;
: FNIP ( F: r1 r2 -- r2 ) (F>) FDROP (>F) ;
: FTUCK ( F: r1 r2 -- r2 r1 r2 ) FSWAP FOVER ;
: FDEPTH ( -- +n ) (FSTACK) (FSTACK#) 2* CELLS + (FSP) - [ 2 CELLS ] LITERAL / ;
: F@ ( a-addr -- ) ( F: -- r ) 2@ (>F) ;
: F! ( a-addr -- ) ( F: r -- ) (F>) ROT 2! ;
