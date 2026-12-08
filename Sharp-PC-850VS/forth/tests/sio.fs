\ The serial and printer words where rt850 has no USART and no printer: with the timeout set
\ to 1 second (779Eh), SIO-EMIT, SIO-TYPE and SIO-KEY time out with 81h (129), SIO-KEY? is false, SIO-BAUD sets 78EDh (9600 = 20h)
\ and rejects 1000; PRT-OPEN gives 84h (132); PRT-EMIT cannot see the missing printer.
\ setup timer 1
\ setup w 779E 0100
\ expect text 0 "0 129 129 0 129 0"
\ expect text 1 "-24 132 0 0 0"
\ expect mem 78ED 20
: MAIN  PAGE 9600 SIO-BAUD SIO-OPEN . 'A' SIO-EMIT . S" AB" SIO-TYPE . SIO-KEY? .
  SIO-KEY . DROP SIO-CLOSE DROP SIO-KEY? . CR
  1000 ['] SIO-BAUD CATCH . DROP PRT-OPEN . 'A' PRT-EMIT . S" HI" PRT-TYPE . PRT-CR . ;
