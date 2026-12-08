;! provides: rt_sioopen rt_sioclose rt_sioemit rt_siokey rt_siokeyq
; The G850V/VS USART (the 11-pin port in UART mode), through the ROM (Sharp-PC-G850VS/docs/06,
; 6.7), with BASIC's settings: 78EDh speed (SIO-BAUD), 78EEh format, 78EFh end-of-file
; character, 779Eh timeout in seconds. Received bytes go to the ROM's ring buffer at 7B00h,
; which is PAD. Each returns an ior: 0, -28 for BREAK, else the BASIC error code (SIOERR:
; 81h timeout, 72h USART not ready, 99h battery).
; Machine-word convention (src/ir/prims.h): argument in HL, results in HL or DE, HL; keep IX.

SIOOPEN equ     0BBF5h
SIOCLOSE equ    0BBFBh
SIOPUT  equ     0BBE9h                  ; A = byte
SIOGET  equ     0BBEFh                  ; A = byte (waits, with the timeout)
SIOPEEK equ     0BB59h                  ; A = next byte, NZ if there is one

; SIO-OPEN ( -- ior ): start the USART (interrupts on)
rt_sioopen:
        push    ix
        call    SIOOPEN
        jr      rt_sio_ior

; SIO-CLOSE ( -- ior ): send the end-of-file character, then stop the USART
rt_sioclose:
        push    ix
        call    SIOCLOSE
        jr      rt_sio_ior

; SIO-EMIT ( char -- ior )
rt_sioemit:
        ld      a, l
        push    ix
        call    SIOPUT
        jr      rt_sio_ior

; SIO-KEY ( -- char ior ): wait for a byte (at most the timeout)
rt_siokey:
        push    ix
        call    SIOGET
        ld      e, a
        ld      d, 0
        jr      nc, rt_sio_ior
        ld      e, d
rt_sio_ior:                             ; Cy = 0: HL = 0; Cy = 1: A = driver code
        pop     ix
        ld      hl, 0
        ret     nc
        or      a
        jr      z, rt_sio_break
        push    de
        call    0BB53h                  ; SIOERR: 7F34h = the BASIC error code
        pop     de
        ld      a, (7F34h)
        ld      l, a
        ld      h, 0
        ret
rt_sio_break:
        ld      hl, -28
        ret

; SIO-KEY? ( -- flag ): true if a byte was received
rt_siokeyq:
        push    ix
        call    SIOPEEK
        pop     ix
        ld      hl, 0
        ret     c
        ret     z
        dec     hl
        ret
