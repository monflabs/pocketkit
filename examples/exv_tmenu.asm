; RAM-data-file menu of the TEXT editor (0F:FFD3h), left with BREAK.
; 0F:FFD3h (D3B7h) clears the screen, shows the "<< RAM DATA FILE >>" menu
; (Init Save Load Kill Files) and dispatches the key: I, S, L, K, F run the
; bank-03h file routines through far calls; BREAK (05h), CLS (0Ch) or
; SHIFT+CLS (0Bh) return to the caller, any other key is ignored. On entry it
; clears 7903h bit 1, so the mode keys (BASIC, TEXT ...) leave the program.
; The TEXT-mode main menu itself is 0F:FFD6h (D4FDh): it resets SP to 7FF8h,
; never returns, and is entered by the TEXT key (see exv_ttext.asm).
; @keys 100
; @expect text 0 "  << RAM DATA FILE >>"
; @expect text 2 " Init  Save  Load  Kill"
; @expect text 3 " Files"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_RFILEMENU
        ret
