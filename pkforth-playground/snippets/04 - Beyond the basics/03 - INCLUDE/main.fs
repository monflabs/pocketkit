\ A program in three files: the other two have their own tabs.

INCLUDE squares.fs
INCLUDE print.fs

: MAIN ( -- )
  6 1 DO  I DUP SQUARED .LINE  LOOP ;
