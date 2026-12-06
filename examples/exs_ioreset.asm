; IORESET (BD51h): close every open stream: RAM-disk files #2/#3 and the 11-pin device.
; Steps (01:F9DAh): set 779Dh bit 0; FCLOSE #2 and #3 (an output file gets its 1Ah
; mark and size); then for the COM device by 78E5h: PIO open -> OUT 62h,0; UART open
; -> SIOCLOSE; legacy serial open for output with IB2 high -> send the EOF character;
; then OUT 18h,0, OUT 60h,0 (legacy mode), 78E5h AND C0h, CLOSSR (port 15h), USART
; reset pulse (74h=1, 73h 0/1/0, 74h=0), clear 779Dh bit 0. Returns Cy = 0.
; Every mode change, RUN, NEW and FILELOADS call it. Use it as "close all" before you
; leave a program that opened files.
; Here: INIT "A.DAT",8 / OPEN for output as #2 / write "HI" / IORESET (no FCLOSE).
; @expect mem 78E5 00
; @expect mem 202F 0300
; @expect mem 203B 48491A
; @expect mem 1F00 00
; @expect out 60
; @expect out 73
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, init-1
        ld      bc, 8
        call    FINIT                   ; header at 2019h here
        ld      hl, name
        ld      b, 2
        ld      c, F_OUT
        call    FOPEN
        ret     c
        ld      a, 'H'
        ld      b, 2
        call    FPUTC
        ld      a, 'I'
        ld      b, 2
        call    FPUTC
        call    IORESET                 ; closes #2: 1Ah written, size 3
        ld      a, 0
        rla
        ld      (1F00h), a              ; Cy = 0
        ret
init:   defm    "\"A.DAT\"", 0Dh
name:   defm    "A       DAT"
