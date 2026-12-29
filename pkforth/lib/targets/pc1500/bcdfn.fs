\ bcdfn.fs - --float bcd on the PC-1500: the functions of the PC-G850VS that this ROM has no routine
\ for, in Forth, right to 9 digits. Compiled after lib/float/bcd.fs, whose words they use.

: FSQU ( F: r1 -- r2 ) FDUP F* ;
: FCUB ( F: r1 -- r2 ) FDUP FDUP F* F* ;
: FCUR ( F: r1 -- r2 ) FDUP F0= IF EXIT THEN FDUP F0< FABS 3E FRCP F** IF FNEGATE THEN ;
: FFACT ( F: r1 -- r2 ) FDUP F0< FDUP FDUP FLOOR F<> OR IF -46 THROW THEN
  FDUP 69E F> IF -43 THROW THEN F>S 1E 1+ 1 ?DO I S>F F* LOOP ;
\ Near zero, exponentials and logarithms lose digits: up to 0.1, x times a polynomial in x*x, whose
\ n+1 coefficients are in a table, the highest power first.
: (FPOLY) ( addr n -- ) ( F: x -- r ) FDUP (FX) F! FDUP F*
  OVER F@ 0 ?DO FOVER F* FLOAT+ DUP F@ F+ LOOP DROP FNIP (FX) F@ F* ;
: (FSMALL) ( -- flag ) ( F: x -- x ) FDUP FABS 0.1E F<= ;
CREATE (FSH) 198412698413E-15 F, 833333333333E-14 F, 166666666667E-12 F, 1E F,
CREATE (FAS) 303819444444E-13 F, -446428571429E-13 F, 0.075E F, -166666666667E-12 F, 1E F,
CREATE (FAT) 111111111111E-12 F, 142857142857E-12 F, 0.2E F, 333333333333E-12 F, 1E F,
: FCOSH ( F: r1 -- r2 ) FEXP FDUP FRCP F+ 0.5E F* ;
: FSINH ( F: r1 -- r2 ) (FSMALL) IF (FSH) 3 (FPOLY) ELSE FEXP FDUP FRCP F- 0.5E F* THEN ;
: FTANH ( F: r1 -- r2 ) (FSMALL) IF FDUP FSINH FSWAP FCOSH F/ EXIT THEN
  FDUP F0< FABS FDUP 15E F> IF FDROP 1E ELSE
  FDUP F+ FEXP FDUP 1E F- FSWAP 1E F+ F/ THEN IF FNEGATE THEN ;
: FASINH ( F: r1 -- r2 ) (FSMALL) IF (FAS) 4 (FPOLY) EXIT THEN
  FDUP F0< FABS FDUP FDUP F* 1E F+ FSQRT F+ FLN IF FNEGATE THEN ;
: FACOSH ( F: r1 -- r2 ) FDUP FDUP F* 1E F- FSQRT F+ FLN ;
: FATANH ( F: r1 -- r2 ) (FSMALL) IF (FAT) 4 (FPOLY) ELSE
  FDUP 1E F+ FSWAP FNEGATE 1E F+ F/ FLN 0.5E F* THEN ;
