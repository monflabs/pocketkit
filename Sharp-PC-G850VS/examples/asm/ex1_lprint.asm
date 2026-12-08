; LPRINT and LLIST statement handlers: 01:FFDF (CAB1h), 01:FFAC (E488h).
; IX = argument text - 1, ended by 0Dh. Both first refuse when another
; 11-pin device is open (port 60h AND 3 <> 0: error 72h). Then:
; - 78E5h bit 0 set (OPEN "LPRT:"): raw byte output on port 18h (LPTSTR
;   path, chapter 6.5), which "succeeds" with nothing connected. LPRINT
;   formats the line into 7D00h first (as PRINT does).
; - otherwise the CE-126P style printer: 79BDh bit 2 must say a printer
;   answered (LLIST, and LPRINT in direct mode, call PRTOPEN first). If not,
;   the statement is SKIPPED (SKIPSTMT) and Cy = 0: no error, no output.
; Leave RUNFLAGS (7F36h) bit 1 clear for LPRINT: in direct mode it expects
; its argument text in TOKBUF (7D00h page; it copies 7D00h to 7C00h and
; moves IX there), and other text gives error 10h.
; Here, no printer: LPRINT "HI" and LLIST return Cy = 0; then with 78E5h
; bit 0 set LPRINT "HI" builds "HI" + 0Dh in 7D00h and sends it on port 18h.
; @setup w 201C 000A04413D350D FF
; @setup w 79E3 2320
; @expect mem 1F00 00 00 00
; @expect mem 7D00 48 49 0D
; @expect out 18
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, args-1
        FAR     V_LPRINTST
        sbc     a, a
        ld      (1F00h), a              ; 00: skipped, no error
        ld      ix, empty-1
        FAR     V_LLISTST
        sbc     a, a
        ld      (1F01h), a              ; 00: skipped
        ld      hl, 78E5h
        set     0, (hl)                 ; as after OPEN "LPRT:"
        ld      ix, args-1
        FAR     V_LPRINTST
        sbc     a, a
        ld      (1F02h), a              ; 00: sent
        ld      hl, 78E5h
        res     0, (hl)
        ret

args:   defm    "\"HI\""
        defb    0Dh
empty:  defb    0Dh
