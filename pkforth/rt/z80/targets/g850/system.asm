;! provides: rt_waitsec rt_battery rt_poweroff rt_pinset rt_pinget
; Time, battery, power and the 11-pin lines, through the ROM (Sharp-PC-G850VS/docs/04).
; Machine-word convention (src/ir/prims.h): argument in HL, result in HL; keep IX.

WAITSEC equ     0BC8Bh                  ; B ticks; B = 0 at the end, > 0 if a key ended it
BATTEST equ     0BC70h                  ; A = settle delay; Cy = 1 if the battery is low
PWROFF2 equ     0BD2Dh                  ; power off as the OFF key; does not return
PINSET  equ     0BC91h                  ; A bits 0-2 -> the 11-pin outputs
PINGET  equ     0BC97h                  ; A bits 0-2 <- the 11-pin inputs

; WAITSEC ( u -- flag ): wait u timer ticks (seconds; u 0-255); true if a key ended the wait.
; It first waits until no key is down.
rt_waitsec:
        ld      a, l
        or      a
        ld      hl, 0
        ret     z                       ; 0 ticks: no wait
        ld      b, a
        push    ix
        call    WAITSEC                 ; destroys BC' DE' HL'
        pop     ix
        ld      a, b
        or      a
        ret     z
        dec     hl                      ; true
        ret

; BATTERY? ( -- flag ): true if the battery is low
rt_battery:
        ld      a, 0Fh                  ; the ROM's settle delay
        call    BATTEST                 ; keeps BC DE HL IX IY
        sbc     a, a
        ld      l, a
        ld      h, a
        ret

; POWER-OFF ( -- ): as the OFF key; the machine restarts in BASIC at power-on
rt_poweroff:
        jp      PWROFF2

; PIN! ( u -- ): the 11-pin output lines (bits 0-2 of u)
rt_pinset:
        ld      a, l
        jp      PINSET                  ; only AF changed

; PIN@ ( -- u ): the 11-pin input lines (bits 0-2)
rt_pinget:
        call    PINGET                  ; only AF changed
        and     07h
        ld      l, a
        ld      h, 0
        ret
