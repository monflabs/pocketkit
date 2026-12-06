; The two printer paths of the 11-pin port (both bit-bang port 18h).
; 1. CE-126P style (bank 01): PRTOPEN (BEB3h) checks that no 11-pin I/O is
;    open, sends a device-select byte and waits for the printer's answer on
;    IB2 (port 1Fh bit 1); OK sets bit 2 of 79BDh.  PRTLINE (BDE1h) prints
;    the 24 characters at 7F10h.  With no printer both return Cy=1;
;    PRTLINE gives A = (7F34h) = 84h (printer error).
; 2. Raw byte output (bank 02, used by LPRINT when 78E5h bit 0 is set):
;    LPTSTR (BF25h) sends B bytes from HL, LPTCRLF (BF1Fh) sends CR LF,
;    PRTBYTE (BCB2h) one byte; 8 bits MSB first on port 18h bit 1, clocked
;    by bit 7, then a strobe on bit 0.  They only wait while IB2 is high, so
;    with nothing connected (IB2 low) they "succeed": Cy=0.
; LPRWAIT (BD81h) waits while IB2 is high (BREAK: Cy=1): here Cy=0 at once.
; @expect out 18
; @expect mem 7000 01 00 01 84 00 00 00
        include "g850.inc"
        org     0100h

        call    PRTOPEN                 ; no printer answers
        call    flag
        ld      (7000h), a
        ld      a, (79BDh)
        and     04h
        ld      (7001h), a              ; "printer ready" bit stays clear

        ld      hl, line                ; 24 characters to 7F10h
        ld      de, 7F10h
        ld      bc, 24
        ldir
        call    PRTLINE
        ld      (7003h), a              ; 84h
        call    flag
        ld      (7002h), a

        ld      hl, ok                  ; raw path
        ld      b, 2
        call    LPTSTR
        call    flag
        ld      (7004h), a
        call    LPTCRLF
        call    flag
        ld      (7005h), a
        call    LPRWAIT                 ; falls into flag: 7006h = its carry
flag:   ld      a, 0                    ; A = carry flag; also kept at 7006h
        rla
        ld      (7006h), a
        ret

line:   defm    "HELLO PRINTER           "
ok:     defm    "OK"
