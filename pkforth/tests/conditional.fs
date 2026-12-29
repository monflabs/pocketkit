\ Conditional compilation, [IF] [ELSE] [THEN] [DEFINED] [UNDEFINED]: true and false parts,
\ nested [IF]s and comments in a skipped part, inside a definition, any case; and the
\ constants that say what the program is compiled for, checked against what the program
\ sees: one CPU-... at most, one TARGET-..., one FLOAT-F32/F64/BCD, /CELL, /FLOAT, BIG-ENDIAN,
\ PKFORTH, and
\ [DEFINED] of a machine word (true only where the platform has it).
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ expect text 0 "A C D F H J"
\ expect text 1 "-1 -1 -1 -1 -1 -1 -1 -1"
\ expect text 2 "-1 -1"

1 [IF] : T1 ." A" ; [ELSE] : T1 ." B" ; [THEN]
0 [IF] : T2 ." B" ; [ELSE] : T2 ." C" ; [THEN]
0 [IF] ( [THEN] ) \ [ELSE] [THEN]
  1 [IF] [ELSE] [THEN] words that are never read
[ELSE] : T3 ." D" ; [THEN]
[DEFINED] DUP [UNDEFINED] NO-SUCH-WORD AND [if] : T4 ." F" ; [else] : T4 ." -" ; [then]
: T5 [DEFINED] SWAP [IF] ." H" [ELSE] ." -" [THEN] ;
: T6 [ 0 ] [IF] ." -" [ELSE] ." J" [THEN] ;

[DEFINED] PSET CONSTANT HAS-PSET
VARIABLE V  1 V !
: CPUS ( -- n ) CPU-Z80 CPU-EZ80 + CPU-68000 + CPU-LH5801 + CPU-6502 + CPU-6809 + CPU-8086 + CPU-HD61700 + ;
: TARGETS ( -- n )
  TARGET-G850 TARGET-Z80 + TARGET-EZ80 + TARGET-TI84CE + TARGET-M68K +
  TARGET-TI92P + TARGET-LH5801 + TARGET-PC1500 + TARGET-6502 + TARGET-C64 + TARGET-6809 +
  TARGET-8086 + TARGET-DOS + TARGET-FX890P + TARGET-Z1GR + TARGET-HD61700 + TARGET-FX870P + TARGET-VX4 + ;
: CELLSIZE ( -- n ) CPU-EZ80 IF 3 EXIT THEN CPU-68000 IF 4 EXIT THEN 2 ;

: MAIN
  T1 SPACE T2 SPACE T3 SPACE T4 SPACE T5 SPACE T6 CR
  TARGETS -1 = .
  CPUS 0= CPUS -1 = OR .                    \ none in the evaluator's --cpu eval24, eval32
  CPUS 0= CELLSIZE /CELL = OR .
  /CELL 1 CELLS = .
  /FLOAT 1 FLOATS = .
  V C@ 0= BIG-ENDIAN = .
  PKFORTH 0> .
  HAS-PSET TARGET-G850 TARGET-FX890P + TARGET-Z1GR + TARGET-FX870P + TARGET-VX4 + = . CR
  /FLOAT FLOAT-F64 IF 4 ELSE 2 THEN CELLS = FLOAT-BCD OR .
  FLOAT-F32 FLOAT-F64 + FLOAT-BCD + -1 = . ;        \ exactly one format
