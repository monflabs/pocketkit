\ BASIC's variables with B@ and B!: BASIC sets A, B (AND leaves an integer in it), D$, XY and
\ P(); the program reads them, and writes numbers rounded to 10 digits, strings cut to 16
\ characters, AB, AB$, X1, C() and M(,). A missing variable reads as 0 or "".
\ pkforth --float bcd
\ setup basic A=12.5
\ setup basic B=-1 AND 300
\ setup basic D$="XY"
\ setup basic XY=4
\ setup basic DIM P(3)
\ setup basic P(2)=-7
\ expect mem 7910 0100250000000000
\ expect mem 7928 0000141421356200
\ expect mem 78E0 48454C4C4F0000000000000000000000
\ expect mem 7650 4142434445464748494A4B4C4D4E4F50
\ expect mem 77F0 5A000000000000000000000000000000
\ expect text 0 "300. XY 2 -7. 8. 0. 0"
\ expect text 1 "HI 2.5 7. 3. 5. 6. WXYZ"
\ expect text 2 "9. WXY"
: P1  B@ B F.  B@ D$ TYPE SPACE  B@ D$ NIP .  2 B@ P() F.  B@ XY 2E F* B! XY B@ XY F.
  B@ ZZ F.  B@ ZZ$ NIP . ;
: P2  S" HI" B! AB$  2.5E B! AB  7E B! X1  B@ AB$ TYPE SPACE  B@ AB F.  B@ X1 F.
  3 DIM C()  1 2 DIM M(,)  3E 3 B! C()  5E 1 0 B! M(,)  6E 0 2 B! M(,)
  3 B@ C() F.  1 0 B@ M(,) F.  0 2 B@ M(,) F.
  2 DIM S$()  S" WXYZ" 2 B! S$()  2 B@ S$() TYPE CR
  1 DIM T$()*3  9E 1 B! P()  1 B@ P() F.  S" WXYZ" 0 B! T$()  0 B@ T$() TYPE ;
: MAIN  B@ A 2E F* B! C  2E FSQRT B! F  S" HELLO" B! C$  S" ABCDEFGHIJKLMNOPQRS" B! E$
  S" Z" B! Z$  P1 CR P2 ;
