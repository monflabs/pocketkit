\ float-stack-f32.fs - --float f32-stack's arithmetic, after lib/float/float-stack.fs: in
\ place on the float stack, by a routine of each processor (rt/CPU/fstack.asm) that reads the
\ floats where they are and calls the float runtime's own: (FS+) ... ( a -- ), a the cell
\ that points at the top float (src/ir/prims.h).
: F+ ( F: r1 r2 -- r3 ) (FSP) (FS+) ;
: F- ( F: r1 r2 -- r3 ) (FSP) (FS-) ;
: F* ( F: r1 r2 -- r3 ) (FSP) (FS*) ;
: F/ ( F: r1 r2 -- r3 ) (FSP) (FS/) ;
: FTRUNC ( F: r1 -- r2 ) (FSP) (FSTRUNC) ;
: FLOOR ( F: r1 -- r2 ) (FSP) (FSFLOOR) ;
: FROUND ( F: r1 -- r2 ) (FSP) (FSROUND) ;
