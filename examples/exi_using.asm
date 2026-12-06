; Set a USING format from a string and format numbers: USINGSET (BEA7h),
; PRTVAL (BF85h), PRTVALP (BE3Bh), PRTVALNU (BDEAh).
; USINGSET is the USING-format parser: X = string descriptor of the format
; ("####,###.##") -> 79F8h flags (20h comma, 08h ^), 79F9h integer places,
; 79FAh decimals + 1, 79FBh number of '&' (string width). An empty string
; (length 0) cancels USING. A bad format gives Cy = 1, 7F34h = 71h.
; PRTVALP (BE3Bh) = PRTVAL after clearing the sticky exponent bits 0-1 of
; 79DFh (the PRINT path). PRTVALNU (BDEAh) = PRTVAL with USING switched off
; for the call (79F8h-79FBh are saved in 79D2h and restored afterwards).
; All three write 25 characters at 7A80h with the decimal point at 7A8Bh.
; @expect mem 1F00 20070300 71
; @expect mem 1F05 20070300
; @expect text 0 "   1234.50"
; @expect text 1 "1234.500000000"
; @expect text 2 "1234.500000000"
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        CLRSCR
        ld      hl, fmt
        ld      a, fmtlen
        call    setstr          ; X = "####,###.##"
        call    USINGSET        ; parse it into 79F8h-79FBh
        ret     c
        ld      hl, USING_FLG
        ld      de, 1F00h
        ld      bc, 4
        ldir                    ; 20 07 03 00

        LDX     v1234
        call    PRTVAL          ; with USING: 7 places incl. sign, 2 decimals
        ld      hl, 7A8Bh - 7
        ld      de, 0000h
        ld      b, 10
        call    PUTSTR          ; "   1234.50" (PRINT adds the comma later)

        LDX     v1234
        call    PRTVALNU        ; ignores USING ...
        ld      hl, 7A87h
        ld      de, 0200h
        ld      b, 14
        call    PUTSTR
        ld      hl, USING_FLG   ; ... and keeps it
        ld      de, 1F05h
        ld      bc, 4
        ldir

        ld      hl, badfmt      ; "#Q": illegal format
        ld      a, 2
        call    setstr
        call    USINGSET
        ld      a, (ERRCODE)
        ld      (1F04h), a      ; 71h
        call    USINGCLR        ; USING off

        LDX     v1234
        ld      hl, FMTFLAGS
        set     0, (hl)         ; as left by an earlier STR$ in E format
        call    PRTVALP         ; clears it: normal format
        ld      hl, 7A87h
        ld      de, 0100h
        ld      b, 14
        jp      PUTSTR

; setstr: X = string descriptor for A bytes at HL
setstr: ld      (REG_X + 5), hl
        ld      (REG_X + 7), a
        ld      a, 0D0h
        ld      (REG_X + 4), a
        ret

fmt:    defm    "####,###.##"
fmtlen  equ     $ - fmt
badfmt: defm    "#Q"
v1234:  defb    00h, 30h, 12h, 34h, 50h, 00h, 00h, 00h  ; 1234.5
