\ f64-ops.fs - --float f64's arithmetic and comparison in Forth, after lib/float/f64.fs, on the
\ processors whose runtime does not have them as routines (src/cpu.h's f64_native): there, the
\ compiler gives these names to the primitives (F64+) (F64-) (F64*) (F64/) (F64CMP) instead.
\ Both give the same bits (src/fmath.c's f64_add()...).

: F+ ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (ADD) (X) (PACK) ;
: F- ( r1 r2 -- r3 ) -32768 XOR F+ ;
: F* ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (MUL) (X) (PACK) ;
: F/ ( r1 r2 -- r3 ) (Y) (UNPACK) (X) (UNPACK) (DIV) (X) (PACK) ;
: (CMP) ( r1 r2 -- n ) \ -1, 0 or 1, 2 if one is a NaN
  (Y) (F>R) (X) (F>R)
  (X) (NAN?) (Y) (NAN?) OR IF 2 EXIT THEN
  (X) (KEY) (Y) (KEY) (X) (Y) (MCMP) ;
