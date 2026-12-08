; Reset the BASIC state and enter the RUN-mode command loop: MODERESET (BFF7h),
; CLRRUNFL (BE26h), RUNLOOP (BFB8h).
; MODERESET returns: it clears 7964h and 7980h-7987h, clears the screen and
; prints the ">" prompt at 0,0, masks 7901h-7904h (7903h &= 7Dh: unlocks
; the mode keys), redraws the status symbols and ends in CLRRUNFL.
; CLRRUNFL: USING off, WAIT 0 (79E5h), DATA pointer (79FEh) = first line,
; and the run flags in 7F35h/7F37h/7965h/797Dh/7931h/79D7h-79DAh.
; RUNLOOP never returns: it shows "RUN MODE" and the ">" prompt and waits for
; a key in the RUN-mode command loop. It does NOT run the program and does
; NOT reset SP; BASMODE (BD48h) sets SP = 7FFEh and then jumps here, so use
; BASMODE to leave a program.
; @jump
; @expect halt
; @expect text 0 "RUN MODE"
; @expect text 1 ">"
; @expect mem 1F00 00 0000 0000
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        ld      hl, 1234h
        ld      (79E5h), hl     ; a WAIT value
        ld      hl, USING_FLG
        ld      (hl), 20h       ; a USING format
        call    MODERESET
        ld      a, (7964h)
        ld      (1F00h), a      ; 00h
        ld      hl, (79E5h)
        ld      (1F01h), hl     ; WAIT 0
        ld      hl, (USING_FLG)
        ld      (1F03h), hl     ; USING off
        jp      RUNLOOP          ; never returns
