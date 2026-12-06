; Legacy 11-pin serial port (bit-banged, settings in 78EDh-78EFh).
; OPENSR (BCE8h) raises the port 18h lines and sets port 15h bit 7 (Xin
; enable); CLOSSR (BCEBh) clears them.  WRASR (BFAFh) sends A, but first
; waits for IB2 (port 1Fh bit 1) - with nothing connected it waits until
; BREAK, then returns Cy=1, A=0 and sets bit 5 of 7F35h.  RDBSR0 (BCDFh)
; waits a short, baud-dependent time for a start bit: Cy=1, A=FFh if none.
; ADCRLF (BCEEh) stores the line end selected by 78EEh at (HL).
; The emulator has no serial device: the setup line holds BREAK down.
; @setup brk 1
; @expect out 15
; @expect out 18
; @expect mem 7000 01 00 20 01 FF
; @expect mem 7010 0D 0A
; @expect mem 7020 00 7B
        include "g850.inc"
        org     0100h

        call    OPENSR
        call    SRBINIT                 ; empty receive buffer at 7B00h
        ld      hl, (78E7h)             ; buffer pointer
        ld      (7020h), hl
        ld      a, 'A'
        call    WRASR                   ; no IB2: ends with BREAK
        ld      (7001h), a              ; A = 0
        ld      a, 0
        rla
        ld      (7000h), a              ; Cy = 1
        ld      a, (7F35h)
        and     20h
        ld      (7002h), a              ; BREAK flag
        call    RDBSR0                  ; nothing arrives
        ld      (7004h), a              ; A = FFh
        ld      a, 0
        rla
        ld      (7003h), a              ; Cy = 1
        ld      hl, 7010h
        call    ADCRLF                  ; 78EEh = 82h: CR LF
        jp      CLOSSR
