\ SOUND stopped by BREAK (pressed during the sound) throws -28.
\ setup keybusy 20000
\ setup keys 100
\ expect mem 7B00 E4FF
: MAIN  1000 7 10 ['] SOUND CATCH PAD ! 2DROP DROP ;
