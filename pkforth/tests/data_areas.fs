\ Only the data areas a program uses are in the output: B's own address is the end of BIG,
\ but BIG is not used, so its 1000 bytes are left out (they used to be kept, and with them
\ every area before). An address one past the end of a table (T 4 +) keeps the table.
\ expect text 0 "5 9 7"
\ expect size-max 900
CREATE BIG 1000 ALLOT
CREATE B 2 ALLOT
CREATE T 4 ALLOT
CREATE U 2 ALLOT
: TOP ( -- addr ) T 4 + ;
: MAIN 5 B ! B @ .  9 TOP 2 - !  TOP 2 - @ .  7 TOP 4 - C!  T C@ . ;
