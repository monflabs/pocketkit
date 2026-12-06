; What BASIC error 56 means: a PRINT comma would tab past column 255.
; PRINT builds its output line in the buffer at 7D00h; 79E7h is the column.
; Each comma moves to the next 12-column tab stop (column + 0Ch). When that
; addition carries past FFh the formatter (02:F335h -> 00:8371h) reports
; error 56h. The manual's Appendix K does not list this code.
; Typed in RUN mode:
;   PRINT 1,1,...,1 with 20 commas: fine, the line ends at column FCh
;   PRINT 1,1,...,1 with 21 commas: ERROR 56 (FCh + 0Ch > FFh)
; Semicolons never raise it: the column wraps past 255 without an error.
; @jump
; @keys 39 05 31 16 06 1E 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 28 39 05 31 16 06 1E 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 18 2C 28
; @expect halt
; @expect mem 7F34 56
; @expect mem 79E7 FC
; @expect text 1 "          1."
; @expect text 5 "ERROR 56"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        TOBASIC
