; SIOINIT (BFC4h) restores the serial defaults - and more: it is the
; system-defaults routine of the cold start.
;   78EDh = 04h (1200 bps)  78EEh = 82h (8 bits, no parity, 1 stop, CR LF)
;   78EFh = 1Ah (EOF char)  779Eh = 02D0h (USART timeout)  77E5h = 02h
; It also turns the RAM hooks 78F7h/78FAh/78FDh into RET, writes JP BC37h
; at 0038h, clears 78F0h/7965h/7798h, sets the IRQ mask (port 17h = 07h)
; and port 70h = 02h.  Use it only when you really want all of that.
; @setup w 78ED 20 C2 0D
; @expect mem 78ED 04 82 1A
; @expect mem 779E D0 02
; @expect mem 0038 C3 37 BC
; @expect out 17
        include "g850.inc"
        org     0100h

        jp      SIOINIT
