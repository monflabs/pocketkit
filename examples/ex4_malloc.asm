; C-runtime heap: malloc 08:FFEE (CMALLOC) and free 08:FFF1 (CFREE) on a heap you set up
; The C runtime's allocator, far-called by bank 10h (08:FFEEh -> DE56h,
; 08:FFF1h -> DECFh). Heap = 7C2Ah base, 7C30h top (last used byte; = base
; when empty), 7C32h limit. Block = flag (1 used, 0 free), size word, data.
; CMALLOC: HL -> word = size; out: word at 7C3Ah = data address, 0 if it
;   does not fit (or size 0). First fit: a free block is reused and split
;   when the rest can hold a header; else the block goes on top.
; CFREE: HL -> word = data address; marks the block free; freeing the top
;   block lowers 7C30h past it and past free blocks below it. Pointers
;   outside 7C2Ah..(7C30h) are ignored. 7C3Ah is left unchanged.
; Both keep BC DE; scratch 7DB5h-7DBEh. Without a running C program these
; RAM words are free to use (they lie in the 7C00h-7DFFh buffer area).
; Here: heap 1800h-1C00h; A(10h), B(20h), C(10h); free B; D(8) reuses B;
; 400h does not fit; free C. 1F00h = results, 1F10h = top after each call.
; @expect mem 1F00 0318 1618 3918 1618 1618 0000 3918
; @expect mem 1F10 1218 3518 4818 4818 4818 4818 1D18
; @expect mem 1813 01 08 00
; @expect mem 181E 00 15 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, 1800h               ; empty heap at 1800h, limit 1C00h
        ld      (7C2Ah), hl
        ld      (7C30h), hl
        ld      hl, 1C00h
        ld      (7C32h), hl
        ld      ix, 1F00h
        ld      hl, 10h
        call    alloc                   ; A
        ld      hl, 20h
        call    alloc                   ; B
        ld      hl, 10h
        call    alloc                   ; C
        ld      hl, (1F02h)
        call    free                    ; free B
        ld      hl, 8
        call    alloc                   ; D reuses B
        ld      hl, 400h
        call    alloc                   ; too big
        ld      hl, (1F04h)
        call    free                    ; free C (last)
        ret
alloc:  ld      (7C3Ah), hl
        ld      hl, 7C3Ah
        FAR     V_CMALLOC
        jr      store
free:   ld      (7C3Ah), hl
        ld      hl, 7C3Ah
        FAR     V_CFREE
store:  ld      hl, (7C3Ah)
        ld      (ix+0), l
        ld      (ix+1), h
        ld      hl, (7C30h)
        ld      (ix+10h), l
        ld      (ix+11h), h
        inc     ix
        inc     ix
        ret
