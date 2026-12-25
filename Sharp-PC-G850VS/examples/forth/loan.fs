\ LOAN: the monthly payment of a loan, and its amortization table year by year.
\ Type the amount, the yearly interest rate in percent and the duration in years. The program
\ gives the monthly payment, then (a key for each page) the interest paid and the balance left
\ at the end of each year, the total interest and the last payment, which takes up the cents
\ the rounding of the other payments left.
\ Shows: BASIC's decimal numbers as the floats (--float bcd), exact to the cent where binary
\ floating point is not, F** for the power, VAL to read a number, and BASIC's variables used as named
\ registers. They stay in BASIC after the run: P amount, R monthly rate, N months, M payment,
\ T total interest, L last payment.
\ pkforth --float bcd
\
\ The test: 200000 at 3.5 % for 20 years, then a key for each page.
\ setup keys 2D 24 24 24 24 24 28 2E 25 35 28 2D 24 28 28 28 28 28 28
\ expect text 0 "YR INTEREST     BALANCE"
\ expect text 1 "TOTAL INTEREST  78380.66"
\ expect text 2 "LAST PAYMENT     1159.78"

CREATE BUF 24 ALLOT
VARIABLE MONTHS
VARIABLE ROW                            \ the screen row of the next line of the table

\ Ask for a number and leave it on the float stack
: ASK ( c-addr u -- ) ( F: -- r )  TYPE BUF 16 ACCEPT CR  BUF SWAP VAL ;

\ Round a sum of money to the cent
: ROUND2 ( F: r1 -- r2 )  100E F* 0.5E F+ FLOOR 100E F/ ;

: .2 ( n -- )  0 <# # # #> TYPE ;
\ Print a sum of money with 2 decimals, right-aligned in width characters
: .MONEY ( width -- ) ( F: r -- )
  FDUP FLOOR STR$  ROT OVER - 3 - SPACES TYPE
  ." ." 100E F* 100E FMOD F>S .2 ;

\ The payment that pays back P in N months at the rate R per month: P R / (1 - (1+R)^-N),
\ or P / N without interest
: PAYMENT ( F: -- r )
  B@ R F0= IF B@ P B@ N F/ ROUND2 EXIT THEN
  B@ P B@ R F*  1E  1E B@ R F+  B@ N FNEGATE  F**  F-  F/ ROUND2 ;

: HEADER  PAGE ." YR INTEREST     BALANCE"  1 ROW ! ;
\ Start a line of the table; on a full screen, wait for a key and start a new page
: NEW-ROW  ROW @ 6 = IF KEY DROP HEADER THEN  CR 1 ROW +! ;

\ Month k: X its interest; Y the interest of the year so far, T in all, B the balance
: MONTH ( k -- )
  B@ B B@ R F* ROUND2 B! X
  B@ X B@ Y F+ B! Y   B@ X B@ T F+ B! T
  MONTHS @ = IF  B@ B B@ X F+ B! L  0E B! B
             ELSE  B@ B B@ M B@ X F- F- B! B  THEN ;

: YEAR-ROW ( year -- )
  NEW-ROW 2 .R  B@ Y 9 .MONEY  B@ B 12 .MONEY  0E B! Y ;

: SCHEDULE
  B@ P B! B  0E B! T  0E B! Y
  HEADER
  MONTHS @ 1+ 1 DO
    I MONTH
    I 12 MOD 0=  I MONTHS @ =  OR IF  I 11 + 12 / YEAR-ROW  THEN
  LOOP
  NEW-ROW ." TOTAL INTEREST" B@ T 10 .MONEY
  NEW-ROW ." LAST PAYMENT  " B@ L 10 .MONEY ;

: MAIN
  PAGE ." LOAN, MONTHLY PAYMENTS" CR
  S" AMOUNT? " ASK B! P
  S" RATE %/YEAR? " ASK 1200E F/ B! R
  S" YEARS? " ASK 12E F* FLOOR  FDUP B! N  F>S MONTHS !
  PAYMENT B! M
  ." PAYMENT" B@ M 16 .MONEY
  KEY DROP SCHEDULE ;
