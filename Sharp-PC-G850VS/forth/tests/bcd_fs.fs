\ F>S with --float bcd: BASIC's own conversion for -32768 to 32767 (truncated toward zero), then
\ 32768 to 65535 as their unsigned cells, as F>S does with --float f32 (INT(r) - 65536, so
\ 40000.7 is 40000); outside, THROW -11.
\ pkforth --float bcd
\ expect text 0 "-32768 32767 -32768 -1"
\ expect text 1 "-1 -25536 -2 2 0"
\ expect text 2 "-11 -11 -11 -11"
: T ( F: r -- ) ['] F>S CATCH IF -11 THEN . ;
: MAIN  PAGE -32768E F>S . 32767E F>S . 32768E F>S . 65535E F>S . CR
  65535.9E F>S . 40000.7E F>S . -2.7E F>S . 2.7E F>S . 0E F>S . CR
  -32769E T 65536E T 98304E T 1E10 T ;
