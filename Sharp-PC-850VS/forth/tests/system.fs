\ WAITSEC (rt850 timer on), BATTERY? (rt850: always good), PIN! and PIN@ (nothing connected).
\ PAD is filled with FFh first, so each 0 was written.
\ setup timer 1
\ setup w 7B00 FFFFFFFFFFFFFFFF
\ expect out 18
\ expect mem 7B00 0000000000000000
: MAIN  2 WAITSEC PAD ! 0 WAITSEC PAD 2 + ! BATTERY? PAD 4 + ! 7 PIN! 0 PIN! PIN@ PAD 6 + ! ;
