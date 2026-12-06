; Load a BAS file into the BASIC area: FILELOADS (BDDBh), the loader of
; the file menu.  In: (790Eh) = number of the file in the TXT/BAS list,
; 1 = first (77ABh bit 0 must be 0).  The program in memory is REPLACED by
; the file body (the FF 00 03 01 prefix of a BAS file is skipped); the
; area is grown or shrunk with MEMINS/MEMDEL.  Then the I/O streams and the
; run state are reset (IORESET, CLRRUNFL).  The file stays on the disk.
; Out: Cy = 0.  BC, DE, HL, IX, IY kept.  A = (7F34h), which is NOT
; cleared: here it still holds 94h left over from FILESAVE.
; Errors: Cy = 1, A = 7F34h: 96h for a TXT file (or a BAS file while 7902h
; bit 3, TEXT mode, is set: then it loads into the TEXT area); 60h no
; memory (read from code).
; ROM bugs: (790Eh) = 0 returns to the address in HL (stack not balanced);
; a number past the end of the list loads from the stale (7911h) with
; Cy = 0.  Always store a valid number first.
; Here: 10 A=5 / 20 PRINT A / 30 GOTO 10 is saved as PROG.BAS, the
; program is emptied, then loaded back from the file.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 79E1 58207020
; @expect mem 2058 FF 000A04413D350D 001404FE60410D 001E06FE2B1F000A0D FF
; @expect mem 1F00 5920
; @expect reg cy 0
; @expect reg a 94
; @expect reg hl 1234
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, name-1
        call    FILESAVE                ; PROG.BAS = first TXT/BAS file
        ret     c

        ld      hl, (BASSTART)          ; empty the program:
        inc     hl
        ld      (hl), 0FFh              ; end marker right after the start
        ld      (BASEND), hl
        ld      (1F00h), hl             ; 2059h

        ld      a, 1
        ld      (SELFILE), a            ; select file 1
        ld      hl, 1234h               ; to show that HL is kept
        jp      FILELOADS

name:   defm    "\"PROG\""
        defb    0Dh
