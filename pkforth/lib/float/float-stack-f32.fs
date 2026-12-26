\ float-stack-f32.fs - --float f32-stack's arithmetic and comparisons, after
\ lib/float/float-stack.fs: on the floats where they are, by routines of each processor that
\ read them there: (FS+) ... ( a -- ) compute in place (rt/CPU/fstack.asm), (FSCMP) ( a -- n )
\ compares the two top floats (rt/CPU/fcmp.asm: -1, 0 or 1, 2 if one is a NaN), a the cell
\ that points at the top float (src/ir/prims.h).
: F+ ( F: r1 r2 -- r3 ) (FSP) (FS+) ;
: F- ( F: r1 r2 -- r3 ) (FSP) (FS-) ;
: F* ( F: r1 r2 -- r3 ) (FSP) (FS*) ;
: F/ ( F: r1 r2 -- r3 ) (FSP) (FS/) ;
: FTRUNC ( F: r1 -- r2 ) (FSP) (FSTRUNC) ;
: FLOOR ( F: r1 -- r2 ) (FSP) (FSFLOOR) ;
: FROUND ( F: r1 -- r2 ) (FSP) (FSROUND) ;
: (FCMP2) ( -- n ) ( F: r1 r2 -- ) (FSP) (FSCMP) (FSP) @ [ 2 FLOATS ] LITERAL + (FSP) ! ;
: F= ( -- flag ) ( F: r1 r2 -- ) (FCMP2) 0= ;
: F<> ( -- flag ) ( F: r1 r2 -- ) (FCMP2) 0<> ;
: F< ( -- flag ) ( F: r1 r2 -- ) (FCMP2) -1 = ;
: F> ( -- flag ) ( F: r1 r2 -- ) (FCMP2) 1 = ;
: F<= ( -- flag ) ( F: r1 r2 -- ) (FCMP2) 1+ 2 U< ;
: F>= ( -- flag ) ( F: r1 r2 -- ) (FCMP2) 2 U< ;
: FMAX ( F: r1 r2 -- r3 ) (FSP) (FSCMP) -1 = IF FNIP ELSE FDROP THEN ;
: FMIN ( F: r1 r2 -- r3 ) (FSP) (FSCMP) -1 = IF FDROP ELSE FNIP THEN ;
