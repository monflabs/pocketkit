; Turn the TEXT area into the BASIC program: TXT2BAS (BD9Fh), the BASIC
; command of the TEXT-mode menu.  No inputs.  The old BASIC program is
; discarded first ((79E3h) = (79E1h)+1), then every TEXT line
; [number hi][number lo][len][ASCII...0Dh] is copied to 7C00h with TABs
; (09h) turned into spaces, tokenised into 7D00h and appended to the
; program.  "GOTO 10" becomes FE 2B 1F 00 0A like a line typed in the
; editor.  The TEXT area is kept (unless memory runs out, exh_txtfull.asm).
; Out: Cy = 0, Z = 1 (A = 0).  Destroys AF BC DE HL IX IY and 7C00h/7D00h.
; Errors: Cy = 1 if even the first line does not fit; 7F34h is NOT set and
; the old program is already gone.  Lines are not sorted or checked.
; Here the TEXT area holds 10 A=5 / 20 PRINT<TAB>A / 30 GOTO 10 and the old
; program is 99 A=1.
; @setup w 2019 FF 000A04413D350D 0014085052494E5409410D 001E08474F544F2031300D FF
; @setup w 2038 FF 006304413D310D FF
; @setup w 7973 19203720
; @setup w 79E1 38203F20
; @expect mem 2039 000A04413D350D 001404FE60410D 001E06FE2B1F000A0D FF
; @expect mem 7973 19203720
; @expect mem 79E1 38205020
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        jp      TXT2BAS
