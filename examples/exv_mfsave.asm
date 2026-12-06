; TEXT menu File > Save 03:FFDCh (FSAVEMENU): ask FILE NAME=? and save the TEXT area
; Far call 03:FFDCh (-> 03:CC36h).  Puts the menu marker on "Save", asks
; "FILE NAME=?" on row 5 (line input, BREAK cancels with Cy = 1), then calls
; FILESAVE (BDCFh) with HL = the typed name.  Only works as in the editor
; when TEXT mode is flagged (7902h bit 3): FILESAVE then takes the name from
; HL and saves the TEXT area as a TXT file; outside TEXT mode it parses IX
; instead and fails (error 10h).  Out: Cy = 0 saved (A undefined), Cy = 1
; error/BREAK.  Destroys AF BC DE HL IX.
; Here: TEXT line 5 "OLD", 7902h bit 3 set, keys X RETURN, then FILESLIST
; (03:FFEEh, CLS) shows "X.TXT" with size 7.  1F00h = A, Cy.
; @setup w 2019 FF 0005 04 4F4C440D FF FF FF
; @setup w 7973 19202120
; @setup w 79E1 22202320
; @keys 12 28 50
; @expect text 0 "     ¤X       .TXT     7"
; @expect mem 1F01 00
; @expect mem 2019 FB582020202020202054585400
; @expect mem 203B 0005044F4C440DFF
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR
        ld      hl, 7902h
        set     3, (hl)                 ; TEXT mode: the menus expect it
        FAR     V_FSAVEMENU
        ld      (1F00h), a
        ld      a, 0
        rla
        ld      (1F01h), a
        FAR     V_FILESLIST
        ld      hl, 7902h
        res     3, (hl)
        ret
