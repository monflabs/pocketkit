; Assembler menu 05:FFFD (ASMMENU vector): "*** ASSEMBLER ***" Assembler / Casl / Pic
; Bank 05h's only vector (-> 05:FF00h); IOCS ASMMENU (BCACh -> 00:9AC0h,
; the ASMBL mode key) reaches it. Clears 7965h bit 2, kana/small kana/2ndF
; (7901h AND E3h), 7902h = 0, 7904h = 0, 779Ah = 0, redraws the symbols (BFE8h),
; IORESET (BD51h), SP = 7FFEh, shows the menu and waits (GETCHR):
; A = the Z80 assembler (05:C000h), C = CASL (CASLMODE BC7Fh),
; P = PIC assembler (far 15:FFEEh); other keys are ignored. When the
; assembler or PIC tool ends, it goes to BASIC (BD48h). Never returns.
; @jump
; @expect halt
; @expect text 0 "  ***  ASSEMBLER  ***"
; @expect text 2 " Assembler  Casl  Pic"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_ASMMENU
