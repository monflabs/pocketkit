; Menu key input 03:FFACh (GETCHRU): a character, letters always upper case
; Far call 03:FFACh (-> 03:C456h), the key reader of every bank-3/0Fh menu
; (TEXT editor menus, "DELETE OK? (Y)" questions).  It is GETCHR with KEY2AS2
; instead of KEY2ASC: letters come back in upper case whatever CAPS says,
; SHIFT gives the symbol.  CAPS/2ndF/DRG are toggled (LOCKKEY) and it waits
; again; the kana key is ignored.  Mode keys leave the program as in GETCHR
; (unless 7903h bit 1 is set).  Out: A = character.  Destroys AF BC HL.
; Here: CAPS (turns CAPS off), A -> 'A'; kana (ignored), SHIFT+A -> '['.
; 1F00h = first char, CAPS bit of 7901h after it, second char.
; @keys 1B 09 1C 89
; @expect mem 1F00 41 00 5B
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_GETCHRU
        ld      (1F00h), a
        ld      a, (LOCKFLAGS)
        and     02h                     ; CAPS bit
        ld      (1F01h), a
        FAR     V_GETCHRU
        ld      (1F02h), a
        ret
