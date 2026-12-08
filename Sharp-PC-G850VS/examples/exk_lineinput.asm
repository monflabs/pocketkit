; Read a whole line of text typed by the user, like BASIC INPUT.
; INPROMPT (BE38h) starts a fresh input line below the last printed row
; (row = (7923h)+1, scrolling if needed), clears the buffer 7C00h-7CFFh to
; 0Dh and prints the '>' prompt. EDGETKEY (BB92h) waits for a key and
; returns its character code; EDKEY (BFDFh) applies it to the line:
; it inserts/overwrites characters and handles BS, DEL, INS and the
; left/right cursor keys. The text ends with 0Dh in 7C00h.
; EDGETKEY does not handle the lock keys, so we pass 10h/11h/13h/14h to
; LOCKKEY (BE5Ch) and redraw the status symbols. Up/down are ignored:
; in the ROM editor they recall program lines.
; Keys typed: H E L L O, CAPS, W, BS, x, CAPS, ! (SHIFT is not emulated,
; so we type 2ndF+Q), RETURN  ->  "HELLOx!"
; @keys 0E 04 29 29 32 1B 03 3A 12 1B 49 02 28
; @expect mem 7C00 48454C4C4F78210D
; @expect text 0 "HELLOx!_"
; @expect reg b 7
        include "g850.inc"
        org     0100h
        ld      a, 0FFh         ; last print row = -1: the input line
        ld      (7923h), a      ; will be row 0
        call    INPROMPT
getk:   call    EDGETKEY        ; A = character / control code
        cp      0Dh             ; RETURN ends the line
        jr      z, done
        cp      1Eh             ; up / down: ignore
        jr      z, getk
        cp      1Fh
        jr      z, getk
        cp      10h             ; 10h 2ndF, 11h kana, 13h DRG, 14h CAPS
        jr      c, edit
        cp      15h
        jr      nc, edit
        cp      12h             ; 12h is INS: an editing key
        jr      z, edit
        call    LOCKKEY         ; toggle the lock bit in 7901h/7903h
        call    SYMREDRAW       ; show it in the status line
        jr      getk
edit:   call    EDKEY           ; insert / delete / move the cursor
        jr      getk
done:   ld      hl, 7C00h       ; count the characters before 0Dh
        ld      b, 0
cnt:    ld      a, (hl)
        cp      0Dh
        ret     z               ; B = length, HL -> terminating 0Dh
        inc     hl
        inc     b
        jr      cnt
