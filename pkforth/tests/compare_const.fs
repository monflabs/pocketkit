\ Comparisons compiled as byte compares in A: with a constant on either side (1144
\ results) and between two variables (676 results), folded into hashes. The values
\ come from pkforth --run.
\ expect text 0 "17742 27225"
\ expect cells=24 text 0 "11158862 6974041"
\ expect cells=32 text 0 "2863285582 2859100761"
VARIABLE V  VARIABLE W  VARIABLE H
: R, 1 AND H @ 2* XOR 7 + H ! ;
: A1 V @ 0 < R, 0 V @ < R, ;
: A2 V @ 1 < R, 1 V @ < R, ;
: A3 V @ 2 < R, 2 V @ < R, ;
: A4 V @ -1 < R, -1 V @ < R, ;
: A5 V @ 5 < R, 5 V @ < R, ;
: A6 V @ 255 < R, 255 V @ < R, ;
: A7 V @ 256 < R, 256 V @ < R, ;
: A8 V @ -256 < R, -256 V @ < R, ;
: A9 V @ 32767 < R, 32767 V @ < R, ;
: A10 V @ -32768 < R, -32768 V @ < R, ;
: A11 V @ 200 < R, 200 V @ < R, ;
: A12 V @ 0 > R, 0 V @ > R, ;
: A13 V @ 1 > R, 1 V @ > R, ;
: A14 V @ 2 > R, 2 V @ > R, ;
: A15 V @ -1 > R, -1 V @ > R, ;
: A16 V @ 5 > R, 5 V @ > R, ;
: A17 V @ 255 > R, 255 V @ > R, ;
: A18 V @ 256 > R, 256 V @ > R, ;
: A19 V @ -256 > R, -256 V @ > R, ;
: A20 V @ 32767 > R, 32767 V @ > R, ;
: A21 V @ -32768 > R, -32768 V @ > R, ;
: A22 V @ 200 > R, 200 V @ > R, ;
: A23 V @ 0 U< R, 0 V @ U< R, ;
: A24 V @ 1 U< R, 1 V @ U< R, ;
: A25 V @ 2 U< R, 2 V @ U< R, ;
: A26 V @ -1 U< R, -1 V @ U< R, ;
: A27 V @ 5 U< R, 5 V @ U< R, ;
: A28 V @ 255 U< R, 255 V @ U< R, ;
: A29 V @ 256 U< R, 256 V @ U< R, ;
: A30 V @ -256 U< R, -256 V @ U< R, ;
: A31 V @ 32767 U< R, 32767 V @ U< R, ;
: A32 V @ -32768 U< R, -32768 V @ U< R, ;
: A33 V @ 200 U< R, 200 V @ U< R, ;
: A34 V @ 0 U> R, 0 V @ U> R, ;
: A35 V @ 1 U> R, 1 V @ U> R, ;
: A36 V @ 2 U> R, 2 V @ U> R, ;
: A37 V @ -1 U> R, -1 V @ U> R, ;
: A38 V @ 5 U> R, 5 V @ U> R, ;
: A39 V @ 255 U> R, 255 V @ U> R, ;
: A40 V @ 256 U> R, 256 V @ U> R, ;
: A41 V @ -256 U> R, -256 V @ U> R, ;
: A42 V @ 32767 U> R, 32767 V @ U> R, ;
: A43 V @ -32768 U> R, -32768 V @ U> R, ;
: A44 V @ 200 U> R, 200 V @ U> R, ;
: ALL A1 A2 A3 A4 A5 A6 A7 A8 A9 A10 A11 A12 A13 A14 A15 A16 A17 A18 A19 A20 A21 A22 A23 A24 A25 A26 A27 A28 A29 A30 A31 A32 A33 A34 A35 A36 A37 A38 A39 A40 A41 A42 A43 A44 ;
: B V @ W @ < R, V @ W @ > R, V @ W @ U< R, V @ W @ U> R, ;
: C1 0 V ! ALL 1 V ! ALL 2 V ! ALL -1 V ! ALL -2 V ! ALL 255 V ! ALL 256 V ! ALL -256 V ! ALL 32767 V ! ALL -32768 V ! ALL 200 V ! ALL -200 V ! ALL 5 V ! ALL H @ U. ;
: P0 0 V ! 0 W ! B 0 V ! 1 W ! B 0 V ! 2 W ! B 0 V ! -1 W ! B 0 V ! -2 W ! B 0 V ! 255 W ! B 0 V ! 256 W ! B 0 V ! -256 W ! B 0 V ! 32767 W ! B 0 V ! -32768 W ! B 0 V ! 200 W ! B 0 V ! -200 W ! B 0 V ! 5 W ! B 1 V ! 0 W ! B 1 V ! 1 W ! B 1 V ! 2 W ! B 1 V ! -1 W ! B 1 V ! -2 W ! B 1 V ! 255 W ! B 1 V ! 256 W ! B 1 V ! -256 W ! B 1 V ! 32767 W ! B 1 V ! -32768 W ! B 1 V ! 200 W ! B 1 V ! -200 W ! B 1 V ! 5 W ! B 2 V ! 0 W ! B 2 V ! 1 W ! B 2 V ! 2 W ! B 2 V ! -1 W ! B 2 V ! -2 W ! B 2 V ! 255 W ! B 2 V ! 256 W ! B 2 V ! -256 W ! B 2 V ! 32767 W ! B 2 V ! -32768 W ! B 2 V ! 200 W ! B 2 V ! -200 W ! B 2 V ! 5 W ! B -1 V ! 0 W ! B ;
: P1 -1 V ! 1 W ! B -1 V ! 2 W ! B -1 V ! -1 W ! B -1 V ! -2 W ! B -1 V ! 255 W ! B -1 V ! 256 W ! B -1 V ! -256 W ! B -1 V ! 32767 W ! B -1 V ! -32768 W ! B -1 V ! 200 W ! B -1 V ! -200 W ! B -1 V ! 5 W ! B -2 V ! 0 W ! B -2 V ! 1 W ! B -2 V ! 2 W ! B -2 V ! -1 W ! B -2 V ! -2 W ! B -2 V ! 255 W ! B -2 V ! 256 W ! B -2 V ! -256 W ! B -2 V ! 32767 W ! B -2 V ! -32768 W ! B -2 V ! 200 W ! B -2 V ! -200 W ! B -2 V ! 5 W ! B 255 V ! 0 W ! B 255 V ! 1 W ! B 255 V ! 2 W ! B 255 V ! -1 W ! B 255 V ! -2 W ! B 255 V ! 255 W ! B 255 V ! 256 W ! B 255 V ! -256 W ! B 255 V ! 32767 W ! B 255 V ! -32768 W ! B 255 V ! 200 W ! B 255 V ! -200 W ! B 255 V ! 5 W ! B 256 V ! 0 W ! B 256 V ! 1 W ! B ;
: P2 256 V ! 2 W ! B 256 V ! -1 W ! B 256 V ! -2 W ! B 256 V ! 255 W ! B 256 V ! 256 W ! B 256 V ! -256 W ! B 256 V ! 32767 W ! B 256 V ! -32768 W ! B 256 V ! 200 W ! B 256 V ! -200 W ! B 256 V ! 5 W ! B -256 V ! 0 W ! B -256 V ! 1 W ! B -256 V ! 2 W ! B -256 V ! -1 W ! B -256 V ! -2 W ! B -256 V ! 255 W ! B -256 V ! 256 W ! B -256 V ! -256 W ! B -256 V ! 32767 W ! B -256 V ! -32768 W ! B -256 V ! 200 W ! B -256 V ! -200 W ! B -256 V ! 5 W ! B 32767 V ! 0 W ! B 32767 V ! 1 W ! B 32767 V ! 2 W ! B 32767 V ! -1 W ! B 32767 V ! -2 W ! B 32767 V ! 255 W ! B 32767 V ! 256 W ! B 32767 V ! -256 W ! B 32767 V ! 32767 W ! B 32767 V ! -32768 W ! B 32767 V ! 200 W ! B 32767 V ! -200 W ! B 32767 V ! 5 W ! B -32768 V ! 0 W ! B -32768 V ! 1 W ! B -32768 V ! 2 W ! B ;
: P3 -32768 V ! -1 W ! B -32768 V ! -2 W ! B -32768 V ! 255 W ! B -32768 V ! 256 W ! B -32768 V ! -256 W ! B -32768 V ! 32767 W ! B -32768 V ! -32768 W ! B -32768 V ! 200 W ! B -32768 V ! -200 W ! B -32768 V ! 5 W ! B 200 V ! 0 W ! B 200 V ! 1 W ! B 200 V ! 2 W ! B 200 V ! -1 W ! B 200 V ! -2 W ! B 200 V ! 255 W ! B 200 V ! 256 W ! B 200 V ! -256 W ! B 200 V ! 32767 W ! B 200 V ! -32768 W ! B 200 V ! 200 W ! B 200 V ! -200 W ! B 200 V ! 5 W ! B -200 V ! 0 W ! B -200 V ! 1 W ! B -200 V ! 2 W ! B -200 V ! -1 W ! B -200 V ! -2 W ! B -200 V ! 255 W ! B -200 V ! 256 W ! B -200 V ! -256 W ! B -200 V ! 32767 W ! B -200 V ! -32768 W ! B -200 V ! 200 W ! B -200 V ! -200 W ! B -200 V ! 5 W ! B 5 V ! 0 W ! B 5 V ! 1 W ! B 5 V ! 2 W ! B 5 V ! -1 W ! B ;
: P4 5 V ! -2 W ! B 5 V ! 255 W ! B 5 V ! 256 W ! B 5 V ! -256 W ! B 5 V ! 32767 W ! B 5 V ! -32768 W ! B 5 V ! 200 W ! B 5 V ! -200 W ! B 5 V ! 5 W ! B ;
: C2 0 H ! P0 P1 P2 P3 P4 H @ U. ;
: MAIN 0 H ! C1 C2 ;
