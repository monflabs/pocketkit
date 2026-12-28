; vxload.asm - the machine code of tools/vxload.bas, which tools/mkvxload.py makes from this file:
; receives a program from the serial port of Casio's FX-870P or VX-4. The file is text, in Jun
; Amano's format PBF: NAME,first address,last address,start address; then lines of bytes in
; hexadecimal, a comma and their sum (pkforth -o prog.pbf writes it).
;
; BASIC opens the port and calls this with MODE110. Interrupts are off and the bytes are read from
; the port as they come, so that no flow control is needed. It is in the ROM's buffer for CALC,
; which has 258 bytes.
        ORG     &H18D3
vx_start:
        GRE     SS,$14                  ; for vx_quit
        PST     UA,&HD5                 ; IZ is for the port, in bank 3
        PRE     IZ,2                    ; its data; its status is the next byte
vx_name:
        CAL     vx_get
        SBC     $0,','
        JR      NZ,vx_name
        CAL     vx_num
        LDW     $4,$10                  ; where to
        CAL     vx_num
        LDW     $6,$10                  ; the last address
        CAL     vx_num
        PRE     IX,vx_run
        STIW    $10,(IX+$31)
        STW     $6,(IX+$31)
        LDW     $12,&H1000              ; below 1000h: memory that the system does not use
        SBCW    $4,$12
        JR      C,vx_line
        LDW     $12,&H1895              ; the end of the area
        LDW     $12,($12)
        SBW     $12,$6
        LD      $0,1
        JR      C,vx_quit               ; 1: the area is too small
        SB      $13,$30                 ; 256 bytes for the program's return stack
        JR      C,vx_quit
vx_line:
        XRW     $2,$2                   ; the sum
vx_byte:
        CAL     vx_digit
        JR      Z,vx_sum
        DIU     $0
        LD      $10,$0
        CAL     vx_digit
        OR      $0,$10
        SBCW    $6,$4
        JR      C,vx_bad
        ST      $0,($4)
        ADW     $4,$30
        LD      $1,$31
        ADW     $2,$0,JR vx_byte
vx_sum:
        CAL     vx_num
        SBCW    $10,$2
        JR      NZ,vx_bad
        SBCW    $6,$4
        JR      NC,vx_line
        LD      $0,$31,JR vx_quit       ; 0: it is here
vx_bad:
        LD      $0,2                    ; 2: an error in the data
vx_quit:
        PRE     SS,$14
        PRE     IX,vx_result
        ST      $0,(IX+$31)
        PST     IA,&H40
        PST     UA,&H54
        RTN

; $0 = the next character. Changes $1, $12, $13.
vx_get:
        LD      $1,(IZ+$30)
        ANC     $1,2                    ; a byte is there
        JR      NZ,vx_get_1
        PST     IA,&H41                 ; the BRK key
        ADBCM   $12,$12,2               ; time for the line, as the ROM gives it
        ADBCM   $12,$12,2
        GRE     KY,$12
        ANC     $12,&H80
        JR      Z,vx_get
        LD      $0,3,JR vx_quit         ; 3: BRK
vx_get_1:
        LD      $0,(IZ+$31)
        ANC     $1,&H38                 ; parity, a byte lost, no stop bit
        JR      NZ,vx_bad
        RTN

; $10 = the decimal number that follows. Takes the character after it. Changes $0, $1, $12, $13.
vx_num:
        XRW     $10,$10
vx_num_1:
        CAL     vx_get
        SB      $0,'0'
        RTN     C
        SBC     $0,10
        RTN     NC
        LDW     $12,$10
        BIUW    $10
        BIUW    $10
        ADW     $10,$12
        BIUW    $10
        LD      $1,$31
        ADW     $10,$0,JR vx_num_1

; $0 = the hexadecimal digit that follows, NZ; Z: a comma. Skips the ends of lines.
vx_digit:
        CAL     vx_get
        SBC     $0,33
        JR      C,vx_digit
        SBC     $0,','
        RTN     Z
        SB      $0,'0'
        SBC     $0,10
        JR      C,vx_digit_1
        SB      $0,7
vx_digit_1:
        SBC     $31,$30                 ; NZ
        RTN
vx_result:
        DB      0                       ; for BASIC: how it went
vx_run: DW      0, 0                    ; the start address, the last address
