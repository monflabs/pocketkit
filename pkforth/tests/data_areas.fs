\ Only the data areas a program uses are in the output: B's own address is the end of BIG,
\ but BIG is not used, so its 1000 bytes are left out (they used to be kept, and with them
\ every area before). An address one past the end of a table (T 2 CELLS +) keeps the table.
\ expect text 0 "5 9 7"
\ expect cpu=z80 size-max 900
\ expect cpu=ez80 size-max 1100
\ expect cpu=lh5801 size-max 2100
CREATE BIG 1000 ALLOT
CREATE B 1 CELLS ALLOT
CREATE T 2 CELLS ALLOT
CREATE U 1 CELLS ALLOT
: TOP ( -- addr ) T 2 CELLS + ;
: MAIN 5 B ! B @ .  9 TOP 1 CELLS - !  TOP 1 CELLS - @ .  7 TOP 2 CELLS - C!  T C@ . ;
