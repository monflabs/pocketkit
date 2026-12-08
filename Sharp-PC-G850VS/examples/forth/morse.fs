\ MORSE: send text in Morse code with the buzzer, and practise reading it.
\ 1: type a line; the program plays it at 12 words per minute and writes the code under it
\ (/ between words). An empty line goes back to the menu.
\ 2: the trainer plays 10 random letters or digits; type each one as you hear it. It shows the
\ code of the ones you missed and the score at the end.
\ Q ends the program.
\ Shows: the sound word SOUND (a tone of about 800 Hz), a timing loop for the silences, a table
\ built at compile time (code outside the definitions runs when the program is compiled), and
\ bit manipulation: a symbol is a byte, 1 then a bit per element, 1 for a dash.
\
\ The test sends "SOS TEST", then quits.
\ setup keys 2C 0A 32 0A 1E 06 04 0A 06 28 28 02
\ expect text 0 "1 SEND  2 TRAIN  Q QUIT"
\ expect text 1 ">SOS TEST"
\ expect text 2 "... --- ... / - . ... -"
\ expect text 3 ">"
\ expect text 4 "1 SEND  2 TRAIN  Q QUIT"
\ expect beeps

12 CONSTANT WPM
66 CONSTANT TONE                        \ one cycle: 1017 + 136 x 66 T-states, about 800 Hz
960 WPM / CONSTANT UNIT                 \ a dot, 1.2 / WPM s, in cycles of the tone
16000 12 WPM */ CONSTANT UNIT-LOOPS     \ a dot of silence, in turns of an empty DO LOOP

CREATE BUF 26 ALLOT

\ Each symbol is one byte: a 1, then one bit per element, 0 for a dot and 1 for a dash
\ (.- is binary 101). CODE, turns the text into the byte when the program is compiled.
: CODE, ( c-addr u -- )
  1 -ROT  0 ?DO  SWAP 2*  OVER I + C@ '-' = 1 AND OR  SWAP  LOOP DROP C, ;
CREATE LETTERS
  S" .-" CODE,   S" -..." CODE, S" -.-." CODE, S" -.." CODE,  S" ." CODE,    S" ..-." CODE,
  S" --." CODE,  S" ...." CODE, S" .." CODE,   S" .---" CODE, S" -.-" CODE,  S" .-.." CODE,
  S" --" CODE,   S" -." CODE,   S" ---" CODE,  S" .--." CODE, S" --.-" CODE, S" .-." CODE,
  S" ..." CODE,  S" -" CODE,    S" ..-" CODE,  S" ...-" CODE, S" .--" CODE,  S" -..-" CODE,
  S" -.--" CODE, S" --.." CODE,
CREATE DIGITS
  S" -----" CODE, S" .----" CODE, S" ..---" CODE, S" ...--" CODE, S" ....-" CODE,
  S" ....." CODE, S" -...." CODE, S" --..." CODE, S" ---.." CODE, S" ----." CODE,

\ The symbol of a character, 0 if it has none
: SYMBOL ( char -- u )
  DUP 'a' 'z' 1+ WITHIN IF 32 - THEN
  DUP 'A' 'Z' 1+ WITHIN IF 'A' - LETTERS + C@ EXIT THEN
  DUP '0' '9' 1+ WITHIN IF '0' - DIGITS + C@ EXIT THEN
  DROP 0 ;

: SILENCE ( units -- )  0 ?DO  UNIT-LOOPS 0 DO LOOP  LOOP ;
: DOT   1 TONE UNIT SOUND ;
: DASH  1 TONE UNIT 3 * SOUND ;

\ The number of elements of a symbol: the position of its leading 1
: ELEMENTS ( u -- n )  0 SWAP BEGIN DUP 1 > WHILE 2/ SWAP 1+ SWAP REPEAT DROP ;

\ Play a symbol, with a silence of 1 dot between its elements and 3 after it; PLAY also
\ writes it
: PLAY-QUIET ( u -- )
  DUP ELEMENTS  BEGIN DUP WHILE
    1-  2DUP RSHIFT 1 AND IF DASH ELSE DOT THEN  1 SILENCE
  REPEAT 2DROP  2 SILENCE ;
: PLAY ( u -- )
  DUP ELEMENTS  BEGIN DUP WHILE
    1-  2DUP RSHIFT 1 AND IF ." -" DASH ELSE ." ." DOT THEN  1 SILENCE
  REPEAT 2DROP  2 SILENCE ;

: SEND ( c-addr u -- )
  0 ?DO
    DUP I + C@  DUP BL = IF DROP ."  /" 4 SILENCE
    ELSE SYMBOL ?DUP IF I IF SPACE THEN PLAY THEN THEN
  LOOP DROP ;

: SEND-LINES
  BEGIN ." >" BUF 24 ACCEPT CR DUP WHILE  BUF SWAP SEND CR  REPEAT DROP ;

\ The trainer
VARIABLE SEED  7 SEED !
: RANDOM ( n -- 0..n-1 )  SEED @ 31421 * 6927 + DUP SEED !  UM* NIP ;
: RANDOM-CHAR ( -- char )  36 RANDOM DUP 26 < IF 'A' + ELSE 26 - '0' + THEN ;
: UPPER ( char -- char' )  DUP 'a' 'z' 1+ WITHIN IF 32 - THEN ;
: TRAIN
  PAGE ." TYPE WHAT YOU HEAR" CR  0
  10 0 DO
    7 SILENCE  RANDOM-CHAR  DUP SYMBOL PLAY-QUIET         ( score char )
    KEY UPPER OVER = IF DROP 1+ ELSE DUP EMIT ." =" SYMBOL PLAY SPACE THEN
  LOOP
  CR ." SCORE " 0 .R ." /10" CR ;

: MAIN
  PAGE
  BEGIN
    ." 1 SEND  2 TRAIN  Q QUIT" CR
    KEY UPPER CASE
      '1' OF SEND-LINES ENDOF
      '2' OF TRAIN KEY DROP ENDOF
      'Q' OF EXIT ENDOF
    ENDCASE
  AGAIN ;
