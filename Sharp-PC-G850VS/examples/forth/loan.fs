\ LOAN: the monthly payment of a loan, and its amortization table year by year.
\ Type the amount, the yearly interest rate in percent and the duration in years. The program
\ gives the monthly payment, then (a key for each page) the interest paid and the balance left
\ at the end of each year, the total interest and the last payment, which takes up the cents
\ the rounding of the other payments left.
\ Shows: BASIC's decimal numbers (the B-words), exact to the cent where binary floating point
\ is not, B^ for the power, VAL to read a number, and BASIC's variables used as named
\ registers. They stay in BASIC after the run: P amount, R monthly rate, N months, M payment,
\ T total interest, L last payment.
\
\ The test: 200000 at 3.5 % for 20 years, then a key for each page.
\ setup keys 2D 24 24 24 24 24 28 2E 25 35 28 2D 24 28 28 28 28 28 28
\ expect text 0 "YR INTEREST     BALANCE"
\ expect text 1 "TOTAL INTEREST  78380.66"
\ expect text 2 "LAST PAYMENT     1159.78"

CREATE BUF 24 ALLOT
VARIABLE MONTHS
VARIABLE ROW                            \ the screen row of the next line of the table

\ Ask for a number and leave it on the B-stack
: ASK ( c-addr u -- ) ( B: -- r )  TYPE BUF 16 ACCEPT CR  BUF SWAP VAL ;

\ Round a sum of money to the cent
: ROUND2 ( B: r1 -- r2 )  B# 100 B* B# 0.5 B+ BINT B# 100 B/ ;

: .2 ( n -- )  0 <# # # #> TYPE ;
\ Print a sum of money with 2 decimals, right-aligned in width characters
: .MONEY ( width -- ) ( B: r -- )
  BDUP BINT B>STR  ROT OVER - 3 - SPACES TYPE
  ." ." B# 100 B* B# 100 BMOD B>S .2 ;

\ The payment that pays back P in N months at the rate R per month: P R / (1 - (1+R)^-N),
\ or P / N without interest
: PAYMENT ( B: -- r )
  B@ R B0= IF B@ P B@ N B/ ROUND2 EXIT THEN
  B@ P B@ R B*  B# 1  B# 1 B@ R B+  B@ N BNEGATE  B^  B-  B/ ROUND2 ;

: HEADER  PAGE ." YR INTEREST     BALANCE"  1 ROW ! ;
\ Start a line of the table; on a full screen, wait for a key and start a new page
: NEW-ROW  ROW @ 6 = IF KEY DROP HEADER THEN  CR 1 ROW +! ;

\ Month k: X its interest; Y the interest of the year so far, T in all, B the balance
: MONTH ( k -- )
  B@ B B@ R B* ROUND2 B! X
  B@ X B@ Y B+ B! Y   B@ X B@ T B+ B! T
  MONTHS @ = IF  B@ B B@ X B+ B! L  B# 0 B! B
             ELSE  B@ B B@ M B@ X B- B- B! B  THEN ;

: YEAR-ROW ( year -- )
  NEW-ROW 2 .R  B@ Y 9 .MONEY  B@ B 12 .MONEY  B# 0 B! Y ;

: SCHEDULE
  B@ P B! B  B# 0 B! T  B# 0 B! Y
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
  S" RATE %/YEAR? " ASK B# 1200 B/ B! R
  S" YEARS? " ASK B# 12 B* BINT  BDUP B! N  B>S MONTHS !
  PAYMENT B! M
  ." PAYMENT" B@ M 16 .MONEY
  KEY DROP SCHEDULE ;
