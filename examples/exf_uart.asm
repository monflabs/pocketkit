; G850V/VS USART (ports 60h, 63h, 70h-74h): open, send, close.
; SIOOPEN (BBF5h) selects UART mode (port 60h = 2), powers the USART
; (74h = 1), resets it (73h pulses), sets the baud rate on port 70h from the
; one-hot 78EDh (70h = 08h + n: 300 bps n=0 ... 9600 bps n=5), the mode on
; 71h, installs JP BC37h at 0038h (receive interrupt) and enables interrupts.
; SIOPUT (BBE9h) sends A; SIOCLOSE (BBFBh) sends the EOF character (78EFh)
; and shuts the USART down.  They return Cy=1 and a driver code in A:
; 00 BREAK, 03 timeout (779Eh timer ticks), 0Eh USART not ready, 0Fh port 1Dh.
; SIOERR (BB53h) turns a driver code into a BASIC error in 7F34h.
; The emulator has no USART, so: SIOPUT times out (timeout set to 2 ticks,
; the timer runs) and SIOCLOSE reports 0Eh -> BASIC error 72 (I/O error).
; @timer
; @setup w 779E 0200
; @expect out 60
; @expect out 70
; @expect out 74
; @expect mem 0038 C3 37 BC
; @expect mem 7000 01 03 01 0E 72
        include "g850.inc"
        org     0100h

        ld      a, 20h                  ; 9600 bps
        ld      (SIOBAUD), a
        call    SIOOPEN
        ld      a, 'A'
        call    SIOPUT                  ; nobody listening: timeout
        ld      (7001h), a
        ld      a, 0
        rla
        ld      (7000h), a
        call    SIOCLOSE                ; TX never ready: 0Eh
        ld      (7003h), a
        push    af
        ld      a, 0
        rla
        ld      (7002h), a
        pop     af
        call    SIOERR                  ; driver code -> BASIC error code
        ld      a, (7F34h)
        ld      (7004h), a
        ret
