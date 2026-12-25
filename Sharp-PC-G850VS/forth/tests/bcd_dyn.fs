\ BASIC's dynamic variables and arrays. BASIC has left XY = 4 in its table (setup); the
\ program doubles it in place, creates AB$ = "HI" and AB = 0.5, DIMs C(3) and S$(1)*3,
\ sets C(2) = XY + 1 and S$(1) = "WXYZ" (cut to 3), and writes at PAD the length of S$(1),
\ the length of the missing ZZ$ and the THROW code of a read of the missing Q(0).
\ The table, from 7697h up: S$(), C(), AB, AB$, XY (each new entry goes below the others).
\ pkforth --float bcd
\ setup w 79FC F176
\ setup w 76F1 5859000B0000080000400000000000
\ expect mem 79FC 9776
\ expect mem 7697 53A00009010003000000575859
\ expect mem 76A4 438000230300080000000000000000000000000000000000009000000000000000000000000000
\ expect mem 76CB 4142000B0000089990500000000000
\ expect mem 76DA 4182001300001048490000000000000000000000000000
\ expect mem 76F1 5859000B0000080000800000000000
\ expect mem 7B00 03000000E7FB
: READQ  0 B@ Q() FDROP ;
: MAIN  B@ XY 2E F* B! XY  S" HI" B! AB$  .5E B! AB
  3 DIM C()  1 DIM S$()*3
  B@ XY 1E F+ 2 B! C()  S" WXYZ" 1 B! S$()
  1 B@ S$() PAD ! DROP  B@ ZZ$ PAD 2 + ! DROP
  ['] READQ CATCH PAD 4 + ! ;
