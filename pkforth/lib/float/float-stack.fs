\ float-stack.fs - --float f32-stack and f64-stack: the floats of --float f32 (IEEE 754 single
\ precision, lib/prelude.fs) or f64 (double precision, lib/float/f64.fs) on a float stack of
\ their own, (FSTACK#) numbers (--fstack). Compiled after those words, which it redefines:
\ a word of the same name used here is the data stack's (a word is hidden until its ;).
\ A float on the float stack is 1 FLOATS bytes (2 or 4 cells), laid out as F! stores it, the
\ stack growing down: the layout of the data stack. The stack words move them in memory;
\ the arithmetic is then lib/float/float-stack-f32.fs's (in place, routines of each
\ processor) or float-stack-f64.fs's. (>F) and (F>) move floats between the two stacks; the
\ compiler's float literals, FCONSTANT and FLITERAL push with (>F). Nothing checks the
\ float stack's depth.

(FSTACK#) FLOATS BUFFER: (FSTACK)
CREATE (FSP) (FSTACK) (FSTACK#) FLOATS + ,      \ the top float
: (>F) ( r -- ) ( F: -- r ) (FSP) @ [ 1 FLOATS ] LITERAL - DUP (FSP) ! F! ;
: (F>) ( -- r ) ( F: r -- ) (FSP) @ DUP FLOAT+ (FSP) ! F@ ;
: (F2>) ( -- r1 r2 ) ( F: r1 r2 -- )
  (FSP) @ DUP [ 2 FLOATS ] LITERAL + (FSP) ! >R R@ FLOAT+ F@ R> F@ ;

\ ---- the stack and memory
: FDUP ( F: r -- r r ) (FSP) @ F@ (>F) ;
: FDROP ( F: r -- ) (FSP) @ FLOAT+ (FSP) ! ;
: FSWAP ( F: r1 r2 -- r2 r1 ) (FSP) @ >R R@ F@ R@ FLOAT+ F@ R@ F! R> FLOAT+ F! ;
: FOVER ( F: r1 r2 -- r1 r2 r1 ) (FSP) @ FLOAT+ F@ (>F) ;
: FROT ( F: r1 r2 r3 -- r2 r3 r1 )
  (FSP) @ >R R@ [ 2 FLOATS ] LITERAL + F@ R@ FLOAT+ F@ R@ F@
  R@ FLOAT+ F! R@ [ 2 FLOATS ] LITERAL + F! R> F! ;
: FNIP ( F: r1 r2 -- r2 ) (FSP) @ >R R@ F@ R> FLOAT+ DUP (FSP) ! F! ;
: FTUCK ( F: r1 r2 -- r2 r1 r2 ) FSWAP FOVER ;
: FDEPTH ( -- +n ) (FSTACK) (FSTACK#) FLOATS + (FSP) @ - [ 1 FLOATS ] LITERAL / ;
: F@ ( a-addr -- ) ( F: -- r ) F@ (>F) ;
: F! ( a-addr -- ) ( F: r -- ) >R (F>) R> F! ;

\ ---- the sign, in place: the top float's high cell, sign-extended
: FNEGATE ( F: r1 -- r2 ) (FSP) @ DUP @ -32768 XOR SWAP ! ;
: FABS ( F: r1 -- r2 ) (FSP) @ DUP @ $7FFF AND SWAP ! ;

\ ---- the other words, on the data stack's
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
