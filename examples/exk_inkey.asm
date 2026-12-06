; INKEY (BE53h) scans the keyboard once and never waits:
; A = key code and Cy = 1 while a key is down, A = 0 and Cy = 0 if none.
; Here: INKEY with no key, then GETKEY (BCFDh) waits for a press of 'A'
; (key code 09h), then INKEY is polled until the key is released.
; GETKEY returns as soon as the key goes down, so a program that wants
; one action per press should wait for the release like this.
; @keys 09
; @expect mem 0200 00 09 09
; @expect reg cy 0
; @expect reg a 0
        include "g850.inc"
        org     0100h
        call    INKEY           ; nothing pressed yet
        ld      (0200h), a      ; -> 00
        call    GETKEY          ; wait: A = key code
        ld      (0201h), a      ; -> 09
        call    INKEY           ; still held: Cy = 1, A = 09
        ld      (0202h), a
release:
        call    INKEY
        jr      c, release      ; loop while a key is down
        ret                     ; A = 0, Cy = 0
