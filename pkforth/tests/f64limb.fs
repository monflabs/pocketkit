\ The limb primitives of --float f64 (src/ir/prims.h, rt/CPU/f64limb.asm), alone, on random
\ numbers of 1 to 7 limbs with their edge cases (limbs all FFFFh, u 0, 1 or small, shifts 0 to
\ 15, equal numbers): 40 trials of each, folded into a hash, printed in the order (N+) (N-)
\ (N*S) (N*+) (N*-) (NSHL) (NSHR) (NCMP) (N/S) (CLZ), then (N/S) by u below 256 (a byte at a
\ time on the Z80, eZ80 and LH5801). The expected hashes are a Python model's
\ of the primitives (the meaning src/front/eval.c gives them), which the evaluator agrees with.
\ expect text 0 "17136 47367 22604"
\ expect text 1 "11486 29815 46988"
\ expect text 2 "38837 18686 44401"
\ expect text 3 "64314 65046"
VARIABLE S  VARIABLE H
: RND ( -- x ) S @ 25173 * 13849 + $FFFF AND DUP S ! ;
CREATE A 8 CELLS ALLOT  CREATE B 8 CELLS ALLOT
: RFILL ( a -- ) 8 0 DO RND OVER I CELLS + ! LOOP DROP ;
: ONES ( a -- ) RND 7 AND IF DROP EXIT THEN 8 0 DO $FFFF OVER I CELLS + ! LOOP DROP ;
: MIX ( x -- ) $FFFF AND H @ 31 * + $FFFF AND H ! ;
: MIXA ( -- ) 8 0 DO A I CELLS + @ MIX LOOP ;
: TRIAL ( -- ) A RFILL B RFILL A ONES B ONES ;
: N# ( -- n ) RND 1 RSHIFT 7 MOD 1+ ;
: U# ( -- u ) RND DUP 3 AND 0= IF 12 RSHIFT THEN ;
: K# ( -- k ) RND 15 AND ;
: SAME ( -- ) RND 1 AND IF B A 8 CELLS MOVE RND 1 AND IF RND A ! THEN THEN ;
: RUN ( xt -- ) 0 H ! 40 0 DO TRIAL DUP EXECUTE MIX MIXA LOOP DROP H @ U. ;
: T1 A B N# (N+) ;
: T2 A B N# (N-) ;
: T3 A U# RND N# (N*S) ;
: T4 A B U# N# (N*+) ;
: T5 A B U# N# (N*-) ;
: T6 A K# N# (NSHL) ;
: T7 A K# N# (NSHR) ;
: T8 SAME A B N# (NCMP) ;
: T9 A U# DUP 0= - N# (N/S) ;
: T10 RND K# RSHIFT (CLZ) ;
: T11 A RND 255 AND DUP 0= - N# (N/S) ;
: MAIN ( -- ) 1 S !
  ['] T1 RUN ['] T2 RUN ['] T3 RUN CR ['] T4 RUN ['] T5 RUN ['] T6 RUN CR
  ['] T7 RUN ['] T8 RUN ['] T9 RUN CR ['] T10 RUN ['] T11 RUN ;
