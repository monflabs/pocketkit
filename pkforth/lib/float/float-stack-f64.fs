\ float-stack-f64.fs - --float f64-stack's arithmetic and comparisons, after
\ lib/float/float-stack.fs: the words of lib/float/f64*.fs (Forth, whose time is in the
\ arithmetic, not in moving the floats) on the floats taken off the float stack, the result
\ put back.
: F+ ( F: r1 r2 -- r3 ) (F2>) F+ (>F) ;
: F- ( F: r1 r2 -- r3 ) (F2>) F- (>F) ;
: F* ( F: r1 r2 -- r3 ) (F2>) F* (>F) ;
: F/ ( F: r1 r2 -- r3 ) (F2>) F/ (>F) ;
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
