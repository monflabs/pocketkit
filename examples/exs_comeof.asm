; COM-port checks without a device: COMISOPEN, COMEOF, UARTEOF, SIOPEEKW.
; COMISOPEN (BB44h): Cy = 0 if the COM channel is open for the current 11-pin mode
;   (port 60h AND 3: 0 legacy -> 78E5h AND 0Eh <> 0; 2 UART -> 78E5h bit 5); else Cy = 1
;   (PIO mode 1 / mode 3: always Cy = 1). No error code is set.
; COMEOF (BBDDh): BASIC EOF(1) for "COM:". Sets 77A8h = 1 and peeks the next byte:
;   legacy input open (78E5h bit 1) -> RDPEEK; UART -> SIOPEEKW. A = FFh if it is 1Ah
;   (or the EOF character), else 0. Errors (Cy = 1, 7F34h): not open 85h; legacy
;   buffer exhausted 80h (driver code 1 through SIOERR).
; UARTEOF (BBE3h): the same for the USART buffer only: A = FFh when the next byte is
;   1Ah OR NOTHING HAS BEEN RECEIVED, else 0; errors through SIOERR.
; SIOPEEKW (BB65h): wait until the USART has a byte (peek, not consumed): NZ, A = byte.
;   Timeout after (779Eh) timer ticks (FFFFh = no timeout): Cy = 1, A = 03h; BREAK:
;   Cy = 1, A = 00h, 7F35h bit 5; port 1Dh bit 0: Cy = 1, A = 0Fh.
; Here: a fake legacy line "A", 1Ah in 7B00h; SIOPEEKW with a 2-tick timeout.
; @timer
; @setup w 779E 0200
; @expect mem 1F00 01 00 01 85 00 FF 01 80 FF 01 03
        include "g850.inc"
        org     0100h

        xor     a
        ld      (IOFLAGS), a
        call    COMISOPEN               ; nothing open
        call    cy
        ld      (1F00h), a              ; 1
        ld      a, 02h                  ; pretend: legacy serial open for input
        ld      (IOFLAGS), a
        call    COMISOPEN
        call    cy
        ld      (1F01h), a              ; 0
        xor     a
        ld      (IOFLAGS), a
        call    COMEOF                  ; not open
        call    cy
        ld      (1F02h), a              ; 1
        ld      a, (ERRCODE)
        ld      (1F03h), a              ; 85h
        ld      a, 02h
        ld      (IOFLAGS), a
        ld      hl, line                ; received line "A", 1Ah, end
        ld      de, 7B00h
        ld      bc, 3
        ldir
        ld      hl, 7B00h
        ld      (78E7h), hl
        ld      a, 80h
        ld      (78ECh), a
        call    COMEOF                  ; next is 'A'
        ld      (1F04h), a              ; 0
        call    RDSKIP
        call    COMEOF                  ; next is 1Ah
        ld      (1F05h), a              ; FFh
        call    RDSKIP
        call    COMEOF                  ; nothing left
        call    cy
        ld      (1F06h), a              ; 1
        ld      a, (ERRCODE)
        ld      (1F07h), a              ; 80h
        xor     a
        ld      (IOFLAGS), a
        call    UARTEOF                 ; empty USART buffer counts as EOF
        ld      (1F08h), a              ; FFh
        call    SIOPEEKW                ; 2 ticks, then timeout
        ld      (1F0Ah), a              ; 03h
        call    cy
        ld      (1F09h), a              ; 1
        ret
cy:     ld      a, 0
        rla
        ret
line:   defb    'A', 1Ah, 0
