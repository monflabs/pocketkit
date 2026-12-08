; FSAVETXT (BC0Dh): write the TEXT area as plain text lines into an existing DAT file.
; IX = byte before the quoted file name (as FINIT). The file must already exist in the
; DAT list (else Cy = 1, 7F34h = 94h). If it is not empty, "FILE OVERWRITE OK? (Y)"
; is shown on row 4 and a key is read: not Y -> Cy = 0, A = that character, file kept.
; Each TEXT line is written WITHOUT its line number, ended by 0Dh 0Ah; then 1Ah. The
; header's used-size word (+16h) is updated. A line that does not fit: Cy = 1,
; 7F34h = 60h, the lines before it stay in the file. FLOADTXT (BC01h) is the reverse.
; Here: program -> TEXT (BAS2TXT), INIT "T.DAT",40, FSAVETXT twice (second: key N),
; then FSAVETXT to a missing file.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 16
; @expect mem 1F00 00 4E 00 94 01
; @expect mem 203B 413D350D0A 5052494E5420410D0A 474F544F2031300D0A 1A
; @expect mem 202F 1800
; @expect text 4 "FILE OVERWRITE OK? (Y)"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, nm-1
        ld      bc, 40
        call    FINIT                   ; T.DAT, empty (header at 2019h here)
        call    BAS2TXT                 ; TEXT area = the 3 program lines
        ld      ix, nm-1
        call    FSAVETXT                ; empty file: written without a question
        call    cy
        ld      (1F00h), a              ; 0
        ld      ix, nm-1
        call    FSAVETXT                ; not empty: asks; key N
        ld      (1F01h), a              ; 'N'
        call    cy
        ld      (1F02h), a              ; 0
        ld      ix, no-1
        call    FSAVETXT                ; no such file
        call    cy
        ld      (1F04h), a              ; 1
        ld      a, (ERRCODE)
        ld      (1F03h), a              ; 94h
        ret
cy:     ld      a, 0
        rla
        ret
nm:     defm    "\"T.DAT\"", 0Dh
no:     defm    "\"X.DAT\"", 0Dh
