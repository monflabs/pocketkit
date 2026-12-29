\ [IF] keeps a part of the source or skips it, while the program is compiled.

CPU-Z80 [IF] : PROCESSOR ." a Z80" ; [THEN]
CPU-EZ80 [IF] : PROCESSOR ." an eZ80" ; [THEN]
CPU-68000 [IF] : PROCESSOR ." a 68000" ; [THEN]
CPU-LH5801 [IF] : PROCESSOR ." an LH5801" ; [THEN]
CPU-6502 [IF] : PROCESSOR ." a 6502" ; [THEN]
CPU-6809 [IF] : PROCESSOR ." a 6809" ; [THEN]
CPU-8086 [IF] : PROCESSOR ." an 8086" ; [THEN]
CPU-HD61700 [IF] : PROCESSOR ." an HD61700" ; [THEN]

BIG-ENDIAN [IF]
: ORDER ." high byte first" ;
[ELSE]
: ORDER ." low byte first" ;
[THEN]

: MAIN ( -- )
  ." This is " PROCESSOR CR
  ." A cell has " /CELL . ." bytes, " ORDER CR
  ." The largest number is " -1 1 RSHIFT . CR ;
