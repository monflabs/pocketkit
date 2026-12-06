; C-library graphics of bank 10h called from assembler: pset, preset, point, line, gcursor, gprint.
; Each takes HL = a block of 16-bit arguments in C order and leaves the C return
; value in 7C3Ah (0 = done, FFFFh = bad argument). pset 10:FFE8 {x,y,mode}: mode
; 0 = set, 1 = XOR, other -> FFFFh. preset 10:FFEB {x,y}. point 10:FFF1 {x,y}:
; 7C3Ah = 1 / 0, FFFFh off screen. line 10:FFEE {x1,y1,x2,y2,mode,mask,type}:
; mode 0 set, 1 reset, 2 XOR; mask = dash pattern (FFFFh solid); type 0 line,
; 1 box, 2 filled box. gcursor 10:FFF4 {x,y} sets GCURX/GCURY. gprint 10:FFF7
; {pointer to a string of upper-case hex pairs}: one 8-dot column per pair at
; GCURX (bottom dot at GCURY), GCURX advances; call it with B = 0 (as the C
; interpreter does); it ends at the terminator with Cy = 1, ERRCODE = 10h and
; 7C3Ah unchanged - ignore that. Coordinates are not clipped: pset/preset skip
; off-screen points, point returns FFFFh for them.
; @expect mem 1F00 00 00 01 00 00 00 FF FF FF FF 00 00 40 00
; @expect pixel 10 5 1
; @expect pixel 12 5 0
; @expect pixel 14 5 0
; @expect pixel 0 10 1
; @expect pixel 143 10 1
; @expect pixel 0 25 1
; @expect pixel 5 25 0
; @expect pixel 40 25 1
; @expect pixel 60 30 1
; @expect pixel 60 26 1
; @expect pixel 61 26 0
; @expect pixel 61 23 1
; @expect reg cy 1
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR                  ; clear the screen (CLS is the BASIC statement)
        ld      hl, p1
        FAR     V_CPSET         ; set (10,5)
        ld      hl, (CRESULT)
        ld      (1F00h), hl     ; 0
        ld      hl, p2
        FAR     V_CPSET         ; XOR (12,5) twice: off again
        ld      hl, p2
        FAR     V_CPSET
        ld      hl, p3
        FAR     V_CPSET         ; set (14,5) ...
        ld      hl, p3
        FAR     V_CPRESET       ; ... and reset it
        ld      hl, p1
        ld      de, 1F02h
        call    point           ; 1
        ld      hl, p3
        call    point           ; 0
        ld      hl, p4
        call    point           ; FFFF: x = 200
        ld      hl, p5
        FAR     V_CPSET         ; mode 2: refused
        ld      hl, (CRESULT)
        ld      (1F08h), hl

        ld      hl, l1
        FAR     V_CLINE         ; full-width line, y = 10
        ld      hl, (CRESULT)
        ld      (1F0Ah), hl
        ld      hl, l2
        FAR     V_CLINE         ; box (0,20)-(20,30)
        ld      hl, l3
        FAR     V_CLINE         ; filled box (30,20)-(50,30)

        ld      hl, gc
        FAR     V_CGCURSOR      ; (60,30)
        ld      hl, gp
        ld      b, 0
        FAR     V_CGPRINT       ; FF 81 81 FF: a small square
        ld      hl, (GCURX)
        ld      (1F0Ch), hl     ; 60 + 4 columns = 64
        ret

point:  push    de
        FAR     V_CPOINT
        pop     de
        ld      hl, CRESULT
        ldi
        ldi
        ret

p1:     defw    10, 5, 0
p2:     defw    12, 5, 1
p3:     defw    14, 5, 0
p4:     defw    200, 5
p5:     defw    16, 5, 2
l1:     defw    0, 10, 143, 10, 0, 0FFFFh, 0
l2:     defw    0, 20, 20, 30, 0, 0FFFFh, 1
l3:     defw    30, 20, 50, 30, 0, 0FFFFh, 2
gc:     defw    60, 30
gp:     defw    hex
hex:    defb    "FF8181FF", 0
