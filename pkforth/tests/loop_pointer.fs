\ DO loops whose I is only used as an address (base I CELLS +, I base +, ...): the back end
\ runs them on the address itself. Also ROT and -ROT inside loops whose index is in BC.
\ Cell loops run on the address only for 1..32768 turns (1..32767 with ?DO), else on the index (L12).
\ The output fits the PC-G850VS screen: 6 lines of at most 24 characters.
\ cells 16
\ (L12 counts turns at the edges of 16-bit cells: 0 DO is 65536 turns.)
\ expect text 0 "2470 2470 190"
\ expect text 1 "0 4 9 16 49"
\ expect text 2 "0 1 2 10 11 12 20 21 22"
\ expect text 3 "82 2330"
\ expect text 4 "1 0 2 1 1 2 2 1 0 2 1 1"
\ expect text 5 "6 0 0 -25536 -32768 0"
\ machine only: L12 reads up to 65536 cells past T, far beyond the data space
CREATE T 20 CELLS ALLOT
CREATE B 20 ALLOT
CREATE UNUSED 4 ALLOT       \ never used: T's end pointer, B's start, must still assemble
VARIABLE N  VARIABLE V
: INIT 20 0 DO I I * T I CELLS + ! LOOP  20 0 DO I B I + C! LOOP ;
: L1 0 20 0 DO T I CELLS + @ + LOOP . ;                 \ base I CELLS +, constant count
: L2 0 N @ 0 DO I CELLS T + @ + LOOP . ;                \ I CELLS base +, count in a variable
: L3 0 20 0 DO B I + C@ + LOOP . ;                      \ bytes
: L4 0 N @ 0 ?DO T I CELLS + @ + LOOP . ;               \ ?DO
: L5 5 2 ?DO T I CELLS + @ . LOOP ;                     \ from 2
: L6 -1 20 0 DO T I CELLS + @ 49 = IF DROP 49 LEAVE THEN LOOP . ;
: L7 3 0 DO 3 0 DO B I + C@ J 10 * + . LOOP LOOP ;      \ inner loop with J
: L8 10 0 DO T I CELLS + @ 1+ T I CELLS + ! LOOP T 9 CELLS + @ . ;   \ two uses
: L9 0 20 10 DO T I CELLS + @ I + + LOOP . ;            \ I also used as a number: not changed
: L10 2 0 DO 1 2 I ROT . . . LOOP 2 0 DO 1 2 I -ROT . . . LOOP ;
: L11 0 4 0 ?DO B I + C@ + LOOP . 0 0 0 ?DO B I + C@ + LOOP . ;
\ turn counts at the edges: 0 with DO is 65536 turns (printed 0), more than 32768 turns
: CNT ( n -- ) 0 SWAP 0 DO T I CELLS + @ V ! 1+ LOOP . ;
: CNT0 0 0 0 DO T I CELLS + @ V ! 1+ LOOP . ;
: L12 0 CNT 40000 CNT 32768 CNT CNT0 ;
: MAIN INIT 20 N ! L1 L2 L3 CR 0 N ! L4 L5 L6 CR L7 CR L8 L9 CR L10 CR L11 L12 ;
