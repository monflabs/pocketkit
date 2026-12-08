; PWROFF2 (BD2Dh) is what the OFF key does: it writes the resume marker
; 5Ah A5h A5h ... to 7F20h-7F27h (the math register Z), closes the I/O
; (IORESET), sets the 11-pin outputs low (PINRESET) and calls POWEROFF
; (BC79h), which switches the LCD and the serial port off and ends in a
; HALT loop with interrupts disabled. It never returns: on a real machine
; the next power-on restarts through BFF4h, which finds the marker and
; warm-starts BASIC. (rt850 does not emulate the wake-up.)
; @expect halt
; @expect mem 7F20 5AA5A5A5A5A5A5A5
; @expect out 40
        include "g850.inc"
        org     0100h

        jp      PWROFF2
