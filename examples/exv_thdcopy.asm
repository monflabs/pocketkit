; HDCOPY statement handler (0F:FFEEh) without a printer.
; HDCOPY [0|1] prints the LCD image through the core routine 0F:FFFDh
; (IOCS HDCOPY BBA4h, A = 0 or 1). Any other argument gives error 10h; an
; 11-pin interface not in mode 0 (port 60h AND 3) gives 72h. The core first
; checks the printer: port 60h AND 3 = 0, no 11-pin channel open (78E5h AND
; 3Eh = 0) and port 1Fh = 05h. Without a printer it returns at once with
; Cy = 0, so the statement does nothing and reports no error (tested here).
; 1F00 = error of HDCOPY 2, 1F01 = Cy after HDCOPY 0 (0), 1F02 = ERRCODE (0).
; @expect mem 1F00 100000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        GSTMT   V_HDCOPYST, "2"
        ld      a, (ERRCODE)
        ld      (1F00h), a
        xor     a
        ld      (ERRCODE), a
        GSTMT   V_HDCOPYST, "0"
        ld      a, 0
        rla                     ; A = Cy
        ld      (1F01h), a
        ld      a, (ERRCODE)
        ld      (1F02h), a
        ret
