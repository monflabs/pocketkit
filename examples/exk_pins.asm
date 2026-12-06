; 11-pin interface, plain output/input lines (legacy SIO pins).
; PINSET (BC91h): A bit 2 -> port 18h bit 0, bit 1 -> bit 1, bit 0 -> bit 7
;   (other bits of port 18h are kept, bit 7 is also the buzzer line).
; PINGET (BC97h): enables the input (port 15h bit 7), reads port 1Fh:
;   A bit 2 = 1Fh bit 2, bit 1 = 1Fh bit 0, bit 0 = 1Fh bit 1.
; PINRESET (BD87h): all outputs low, input disabled.
; @expect out 18
; @expect out 15
; @expect mem 0200 83 00 00
        include "g850.inc"
        org     0100h
        ld      a, 07h          ; all three outputs high
        call    PINSET
        in      a, (18h)
        ld      (0200h), a      ; 83h
        call    PINGET          ; nothing connected in the emulator: 0
        ld      (0201h), a
        call    PINRESET
        in      a, (18h)
        ld      (0202h), a      ; 00h
        ret
