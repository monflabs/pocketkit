; Intel HEX over the legacy 11-pin serial port: HEXSEND (BE0Bh).
; In:  DE = first address, HL = last address (inclusive),
;      BC = offset added to the addresses written in the records.
; It builds each record (at most 16 data bytes) at 7B00h with the line end
; selected by 78EEh (82h after a cold start: CR LF), then sends it with
; WSTSR. Here 6 bytes at 1000h, sent as if they were at 0100h (BC = F100h):
; ":06010000010203040506E4" CR LF.
; The emulator has no serial device: nothing raises IB2 (port 1Fh bit 1), so
; the send waits until BREAK, pressed by the test after 200000 T-states.
; BREAK returns Cy = 1, A = 0.
; @setup w 1000 010203040506
; @keys 100
; @setup keybusy 200000
; @expect mem 7B00 3A303630313030303030313032303330343035303645340D0A
; @expect mem 7000 01 00
        include "g850.inc"
        org     0100h

        ld      de, 1000h       ; first byte
        ld      hl, 1005h       ; last byte
        ld      bc, 0F100h      ; 1000h + F100h = 0100h in the record
        call    HEXSEND
        ld      (7001h), a      ; A = 0: BREAK
        ld      a, 0
        rla
        ld      (7000h), a      ; Cy = 1
        ret
