; SPOUT / SPINP statement handlers (0F:FFD9h / 0F:FFDCh): bit-serial I/O on the 11-pin port.
; Arguments (ASCII, IX = byte before them, 0Dh at the end):
;   SPOUT mode,bits,count,address   mode 0-1, bits 1-8, count 1-255
;   SPINP mode,bits,count,address   mode 0-2, bits 1-8, count 1-255
; Range errors give 33h, a missing comma 10h. With the 11-pin interface not in
; mode 0 (port 60h AND 3 <> 0) the handlers stop with error 72h. Then SPOUT
; clocks `count` bytes out of memory, `bits` bits each, LSB first, on port 18h
; (bit 1 = data, bit 7 = clock); SPINP clocks port 18h and samples port 1Fh into
; memory (bytes aimed at 8000h-FFFFh are not stored). Interrupts are masked
; through port 17h during the transfer. The emulator has no device on the pins:
; this example checks the argument errors and that SPOUT drives port 18h.
; Errors at 1F00: SPOUT mode 2, SPINP bits 9, SPOUT count 0, SPINP without commas.
; @expect mem 1F00 33333310
; @expect out 18
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        GSTMT   V_SPOUTST, "2,8,1,&H1F10"
        ld      a, (ERRCODE)
        ld      (1F00h), a
        GSTMT   V_SPINPST, "0,9,1,&H1F10"
        ld      a, (ERRCODE)
        ld      (1F01h), a
        GSTMT   V_SPOUTST, "0,8,0,&H1F10"
        ld      a, (ERRCODE)
        ld      (1F02h), a
        GSTMT   V_SPINPST, "0"
        ld      a, (ERRCODE)
        ld      (1F03h), a
        GSTMT   V_SPOUTST, "0,8,2,&H1F00"   ; send two bytes
        ret
