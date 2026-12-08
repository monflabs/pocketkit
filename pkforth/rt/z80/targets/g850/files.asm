;! provides: rt_finit rt_fopen rt_fgetc rt_fputc rt_fclose rt_fkill
; The RAM disk's DAT files, through the ROM (Sharp-PC-G850VS/docs/06, 6.4), for the File-Access
; words of lib/targets/g850.fs. Each returns an ior: 0, or the ROM's error code (the BASIC error
; byte, as in 7F34h; the driver codes of FGETC/FPUTC are converted with SIOERR).
; Machine-word convention (src/ir/prims.h): arguments in BC, DE, HL (top last), results in HL
; or DE, HL; keep IX.

FINIT   equ     0BC07h                  ; IX = name - 1 ("NAME.EXT" + 0Dh), BC = capacity
FOPEN   equ     0BC13h                  ; HL = 11-byte name, B = 2/3, C = 1 in / 2 out / 3 append
FGETC   equ     0BC19h                  ; B: A = byte (1Ah at the end)
FPUTC   equ     0BC1Fh                  ; A = byte, B
FCLOSE  equ     0BC25h                  ; B
FEOF    equ     0BC2Bh                  ; B: A = FFh at the end
FILEKILL equ    0BDBDh                  ; IX = name - 1; 77ABh bit 0 = the DAT list
SIOERR  equ     0BB53h                  ; A = driver code -> 7F34h = BASIC error code

; (FINIT) ( c-addr capacity -- ior ): create a DAT file; c-addr = "NAME.EXT" + 0Dh. The caller
; deletes an existing file first (FINIT would ask FILE INITIALIZE OK?). Closes open files.
rt_finit:
        ld      b, h
        ld      c, l
        push    ix
        push    de
        pop     ix
        dec     ix
        call    FINIT
        pop     ix
        jr      rt_f_ior

; (FOPEN) ( c-addr11 fileid mode -- ior )
rt_fopen:
        ld      a, l                    ; mode
        ld      h, b
        ld      l, c                    ; HL = the 11-byte name
        ld      b, e                    ; file number
        ld      c, a
        push    ix
        call    FOPEN
        pop     ix
rt_f_ior:                               ; Cy = 0: HL = 0; Cy = 1: HL = A, the error code
        ld      hl, 0
        ret     nc
        ld      l, a
        ret

; (FGETC) ( fileid -- char ior ): the next byte, or char = -1 at the end of the file
rt_fgetc:
        ld      b, l
        push    ix
        push    bc
        call    FEOF                    ; A = FFh at the end; Cy = 1, A = error code
        pop     bc
        jr      c, rt_fgetc_err
        ld      de, -1
        inc     a
        jr      z, rt_fgetc_ret
        call    FGETC
        ld      e, a
        ld      d, 0
        call    c, rt_f_drv
rt_fgetc_ret:
        pop     ix
        jr      rt_f_ior
rt_fgetc_err:
        ld      de, 0
        pop     ix
        jr      rt_f_ior

; (FPUTC) ( char fileid -- ior )
rt_fputc:
        ld      a, e
        ld      b, l
        push    ix
        call    FPUTC
        call    c, rt_f_drv
        pop     ix
        jr      rt_f_ior

rt_f_drv:                               ; A = driver code -> A = BASIC code, Cy = 1
        push    de
        call    SIOERR
        pop     de
        ld      a, (7F34h)
        scf
        ret

; CLOSE-FILE ( fileid -- ior )
rt_fclose:
        ld      b, l
        push    ix
        call    FCLOSE
        pop     ix
        jr      rt_f_ior

; (FKILL) ( c-addr -- ior ): delete a DAT file; c-addr = "NAME.EXT" + 0Dh. Closes open files.
rt_fkill:
        push    ix
        push    hl
        pop     ix
        dec     ix
        ld      hl, 77ABh
        set     0, (hl)                 ; search the DAT list
        call    FILEKILL
        ld      hl, 77ABh
        res     0, (hl)                 ; keeps Cy
        pop     ix
        jr      rt_f_ior
