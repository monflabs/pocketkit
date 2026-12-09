; ======================================================================
; Hand-maintained part of g850.inc: RAM variables, I/O ports, key and
; character codes, error codes and far-call vectors that are NOT in the
; IOCS jump table. research/tools/mkinc.py copies this file into inc/g850.inc.
; Edit this file, not g850.inc. Chapter numbers refer to the guide in ../docs/g850/ (start at 00-introduction.md).
; ======================================================================

; ---------------------------------------------------------------- memory map (ch. 2, 6)
USERSTART   equ 0100h       ; first byte of the machine-code (USER) area
FILETOP     equ 7FFEh       ; word: end of the USER area = start of the file area (volume header)
DATSTART    equ 77B9h       ; word: first DAT (FCh) file header = end of the TXT/BAS files
TEXTSTART   equ 7973h       ; word: TEXT area start marker (FFh)
TEXTEND     equ 7975h       ; word: TEXT area end marker (FFh)
BASSTART    equ 79E1h       ; word: BASIC program start marker (FFh); first line at (BASSTART)+1
BASEND      equ 79E3h       ; word: BASIC program end marker (FFh)
VARBOTTOM   equ 79FCh       ; word: lowest byte of the named variables (7700h = none)
                            ; free memory = (VARBOTTOM) - (BASEND) - 1
FIXVARS     equ 7800h       ; fixed variables, 8 bytes each: Z at 7800h ... A at 78C8h
VAR_A       equ 78C8h       ; address of variable c = VAR_A - 8*(c-'A')
INBUF       equ 7C00h       ; input line buffer (256 bytes, ends with 0Dh); LISTLINE output
TOKBUF      equ 7D00h       ; tokenised-line buffer (one page)
STRBUF      equ 7E00h       ; BASIC string buffer (one page)
TMPTEXT     equ 7EE0h       ; scratch text at the end of the string buffer (RETARRAY's DIM text)
STRPOS      equ 79F7h       ; next free offset in STRBUF (EVAL resets it to 0)
BANKSHADOW  equ 7900h       ; number of the ROM bank mapped at C000h (keep in sync with port 69h)

; ---------------------------------------------------------------- I/O ports
P_KEYIN     equ 10h         ; IN: keyboard matrix lines
P_KEYSTR    equ 11h         ; OUT: key strobes 0-7
P_KEYSTR2   equ 12h         ; OUT: key strobes 8-9 (bits 0-1)
P_SHIFT     equ 13h         ; IN bit 0: SHIFT key
P_TIMER     equ 14h         ; 1-second timer
P_PIO       equ 18h         ; 11-pin outputs, buzzer (bits 6-7)
P_ROMSEL    equ 19h         ; ROM select (high nibble cleared by SETBANK)
P_IRQ       equ 1Fh         ; IN bit 7: ON/BREAK
P_BANK      equ 69h         ; ROM bank at C000h
P_LCDCMD    equ 40h         ; LCD command / status (bit 7 = busy)
P_LCDDATA   equ 41h         ; LCD data (one dummy read after setting the address)

; ---------------------------------------------------------------- display (ch. 3)
SCRCOLS     equ 24          ; text columns
SCRROWS     equ 6           ; text rows
SCRCELLS    equ 144         ; SCRCOLS * SCRROWS (RPTCHR count to clear the screen)
SCRW        equ 144         ; pixels
SCRH        equ 48
PRTCOL      equ 7920h       ; PRINT/LOCATE column (0-23), also cursor column
PRTROW      equ 7921h       ; PRINT/LOCATE row (0-5), also cursor row
LASTCOL     equ 7922h       ; column of the last character PRINT wrote
LASTROW     equ 7923h       ; row of the last PRINT line (FFh after CLS); NEXTROW uses it
PRTFLAGS    equ 797Dh       ; bit 0: next PRINT starts at PRTCOL/PRTROW
LCDTOP      equ 790Dh       ; LCD page (0-7) shown on screen row 0 (hardware scroll offset)
CURCHAR     equ 79E8h       ; character under the cursor (CURBLINK)
CONTRASTV   equ 779Ch       ; LCD contrast (LCDINIT)
STATFLAGS   equ 7901h       ; status flags 7901h-7904h, drawn by SYMREDRAW
LOCKFLAGS   equ 7901h       ; bit 0 BUSY, 1 CAPS, 2 kana, 3 small kana, 4 2ndF
SYSFLAGS    equ 7903h       ; bit 0 low battery, bit 1 mode keys locked, bits 4-6 angle unit

; ---------------------------------------------------------------- graphics (ch. 3.8)
GPATTERN    equ 777Dh       ; word: dash pattern, FFFFh = solid (boot value 0 draws nothing!)
GMODE       equ 777Fh       ; 0 reset, 1 set, 2 XOR
GM_RESET    equ 0
GM_SET      equ 1
GM_XOR      equ 2
GLINEX      equ 7967h       ; word: LINE/BOX end point X (also the "last point")
GLINEY      equ 7969h       ; word: LINE/BOX end point Y
GCURX       equ 79DBh       ; word: GCURSOR / GPRINT X
GCURY       equ 79DDh       ; word: GCURSOR / GPRINT Y (bottom dot of the 8-dot column)
GWAIT       equ 79E5h       ; BASIC WAIT value honoured by BOX/BOXF (0 = no delay)
; CIRCLE parameter block (32 bytes, HL -> V_CIRCBLK)
CB_X        equ 00h         ; word
CB_Y        equ 02h         ; word
CB_R        equ 04h         ; word
CB_START    equ 06h         ; BCD start angle (degrees)
CB_END      equ 0Eh         ; BCD end angle
CB_RATIO    equ 16h         ; BCD vertical ratio
CB_MODE     equ 1Eh         ; 0 R, 1 S, 2 X
CB_FILL     equ 1Fh         ; 0 none, 1-6 PAINT pattern
CB_SIZE     equ 20h
CB_RADS     equ 7C6Dh       ; 2 flags: draw a radius at the start / end angle (clear them)

; ---------------------------------------------------------------- keyboard (ch. 4)
; key codes from GETKEY / INKEY / KEYSCAN (SHIFT adds 80h)
K_OFF       equ 01h
K_Y         equ 07h
K_BASIC     equ 19h
K_TEXT      equ 1Ah
K_CAPS      equ 1Bh
K_KANA      equ 1Ch
K_TAB       equ 1Dh
K_SPACE     equ 1Eh
K_DOWN      equ 1Fh
K_UP        equ 20h
K_LEFT      equ 21h
K_RIGHT     equ 22h
K_ANS       equ 23h
K_0         equ 24h
K_RETURN    equ 28h
K_1         equ 2Ch
K_INS       equ 33h
K_BS        equ 3Ah
K_2NDF      equ 49h
K_CLS       equ 50h
K_BREAK     equ 51h
K_MULTI     equ 52h         ; several keys down
K_SHIFT     equ 80h         ; added to the code when SHIFT is down
K_APO       equ 7Eh         ; GETKEY pseudo code: auto power-off timeout
; character codes from GETCHR / KEY2ASC
CH_BASIC    equ 01h
CH_TEXT     equ 02h
CH_BREAK    equ 05h
CH_OFF      equ 06h
CH_BS       equ 08h
CH_TAB      equ 0Ah
CH_CLS      equ 0Ch
CH_RETURN   equ 0Dh
CH_INS      equ 12h
CH_RIGHT    equ 1Ch
CH_LEFT     equ 1Dh
CH_UP       equ 1Eh
CH_DOWN     equ 1Fh
CH_KEYWORD  equ 0FEh        ; keyword key: B = token
; RAM hooks (C9h = RET after cold start; put JP yourcode there)
HOOK_INKEY  equ 78F7h       ; INKEY with serial key input
HOOK_KEY2A  equ 78FAh       ; KEY2ASC/KEY2AS2: A = key code in and out
HOOK_GETKEY equ 78FDh       ; start of GETKEY

; ---------------------------------------------------------------- numbers (ch. 5)
REG_X       equ 7F10h       ; math accumulator X (8-byte packed BCD)
REG_Y       equ 7F18h       ; operand Y; 16-bit integer results land in 7F18/7F19
REG_Z       equ 7F20h
REG_W       equ 7F28h
MATHSIGNS   equ 7F31h       ; unpacked convention: bit 0 sign of X, bit 1 sign of Y
INTMODE     equ 7F32h       ; low nibble: range mode for FTOINTM
ERRCODE     equ 7F34h       ; BASIC error number (BCD) after Cy = 1
HYPTOKEN    equ 7F0Ah       ; token selecting the function of V_HYP (8Ah-8Fh)
CALCOP      equ 796Dh       ; operator char for V_CALCOP: '+' '-' '*' '/'
ANGLE       equ 7903h       ; angle unit in the upper bits
ANG_RAD     equ 10h
ANG_GRAD    equ 30h
ANG_DEG     equ 60h
DMSFLAG     equ 773Eh       ; 1 = accept DMS literals in TOKENIZE/EVAL
USING_FLG   equ 79F8h       ; PRINT USING flags: 08h exponent, 20h comma
USING_INT   equ 79F9h       ; number of integer '#'
USING_DEC   equ 79FAh       ; decimals + 1; 0 = no USING
EVALSP      equ 79F5h       ; evaluator stack index (10h = empty)
EVALSTK     equ 7A00h       ; evaluator stack: slot = EVALSTK + (EVALSP) - 8
EVALARGC    equ 79F2h       ; argument count for REC/POL/LEFT$/RIGHT$/MID$
STRMARK     equ 0D0h        ; byte 4 of a string descriptor (byte 5/6 address, 7 length)
FMTFLAGS    equ 79DFh       ; bit 0: STR$ chose exponent format -- sticky! clear bits 0-1 before STR$
PRTVALBUF   equ 7A80h       ; PRTVAL output text (decimal point at 7A8Bh)
UNPACKX     equ 818Ah       ; bank 0, direct CALL: X sign nibble -> MATHSIGNS
PACKX       equ 81ACh       ; bank 0: MATHSIGNS bit 0 -> X sign nibble
ROUND10     equ 81BBh       ; bank 0: round unpacked X to 10 digits
; short aliases used by math.inc and the chapter-4 examples
FP_X        equ REG_X
FP_Y        equ REG_Y
FP_SIGNS    equ MATHSIGNS
FP_IMODE    equ INTMODE
FP_ERR      equ ERRCODE
FP_HYP      equ HYPTOKEN
FP_OP       equ CALCOP
EV_SP       equ EVALSP
EV_STK      equ EVALSTK
EV_ARGC     equ EVALARGC

; ---------------------------------------------------------------- error codes (BCD, appendix A)
E_SYNTAX    equ 10h
E_MODE      equ 12h
E_OVERFLOW  equ 20h
E_DIV0      equ 21h
E_ILLEGAL   equ 22h
E_NODIM     equ 31h     ; array not DIMed
E_RANGE     equ 33h
E_TYPE      equ 90h     ; type mismatch (string where a number is expected, or the reverse)
E_NOLINE    equ 40h
E_NOMEM     equ 60h
E_IO        equ 72h
E_FILEOVF   equ 77h
E_TIMEOUT   equ 81h
E_PRINTER   equ 84h
E_NOTOPEN   equ 85h
E_INUSE     equ 86h
E_EOF       equ 87h
E_NOFILE    equ 94h
E_FILENAME  equ 95h
E_FILETYPE  equ 96h

; ---------------------------------------------------------------- files and BASIC lines (ch. 6)
LINEPTR     equ 7F3Ah       ; current line: address of its line-number high byte
LINEAUX     equ 7F3Ch       ; LINEFIND: number found / PREVLINE: line address
DELFROM     equ 7F0Ah       ; DELLINES: first byte to delete
LINEBUF     equ 7C00h       ; LISTLINE output text
SELFILE     equ 790Eh       ; 1-based number of the selected file in the current list (FILELOADS, FLOADTXT)
SELHDR      equ 7911h       ; word: header address of the selected file
TXTSTEP     equ 78E3h       ; word: line-number step used by FLOADTXT (10)
MODEFLAGS   equ 7902h       ; bit 3 = TEXT mode (checked by the file loaders)
XSAVE       equ 79C8h       ; 8-byte number slot exchanged with X by XSWAPM
DATMODE     equ 77ABh       ; bit 0: file routines work on the DAT list
VOLHDR      equ 19h         ; size of the volume header at (FILETOP)
FHDR        equ 22h         ; size of a file header (data at header + 22h)
F_TYPE      equ 00h         ; FBh TXT/BAS, FCh DAT
F_NAME      equ 01h         ; 8 + 3 bytes, space padded, no dot
F_SIZE      equ 11h         ; word: header + capacity
F_USED      equ 16h         ; word: bytes used incl. the 1Ah end mark
F_OPEN      equ 19h         ; open mode while open, else 0
FT_TXT      equ 0FBh
FT_DAT      equ 0FCh
FCB2        equ 77BBh       ; control block of file #2 (20 bytes)
FCB3        equ 77D0h       ; control block of file #3
IOFLAGS     equ 78E5h       ; bit 6 #2 open, bit 7 #3 open, bit 5 UART, bits 1-3 11-pin SIO
F_IN        equ 1           ; FOPEN modes (register C)
F_OUT       equ 2
F_APPEND    equ 3
EOFCHAR     equ 1Ah
SIOBAUD     equ 78EDh       ; one-hot: 01h=300 ... 20h=9600
SIOFMT      equ 78EEh       ; data bits, parity, stop bits, line end
SIOEOF      equ 78EFh       ; end-of-file character
SIOTIMEOUT  equ 779Eh       ; word: USART timeout in timer ticks

; interpreter and system state (ch. 7, 8)
CALLIX      equ 79B5h       ; BASIC CALL: saved text pointer, reloaded into IX after RET
VNAME       equ 7F0Ah       ; variable name: 1st char, 2nd char + type bits
VFLAGS      equ 7F33h       ; parser flags: bit1 create, bit2 string, bit3 array, bit4 fixed, bit5 read
ARRIDX      equ 79D0h       ; ARRADDR's indexes: 79D0h the last (j of M(i,j), i of C(i)), 79D1h the first
EVSTATE     equ 7F37h       ; evaluator state: bit1 operand seen, bit5 ')' seen
RUNFLAGS    equ 7F36h       ; bit1 direct mode, bit6 statement follows IF
PWFLAGS     equ 79D9h       ; bit4 password set
DISPFLG     equ 79DAh       ; bit0 show direct-mode results
CONSTVAL    equ 7990h       ; CONST constant (8-byte BCD)
CALCMEM     equ 7998h       ; calculator memory M (8-byte BCD)
LASTNUM     equ 79A0h       ; last numeric result, recalled by the ANS key
ANSVAL      equ 79A0h       ; = LASTNUM (79C8h is XSAVE, a second copy)
USINGSAV    equ 79D2h       ; saved USING format (4 bytes)
DATAPTR     equ 79FEh       ; READ/DATA pointer
KEYSTATE    equ 7965h       ; GETKEY state: bit0 key reported, bit1 repeat, bit2 blink
KEYRPTCNT   equ 797Eh       ; key-repeat counter
KEYRPTDLY   equ 78F1h       ; repeat delay (50h)
KEYRPTINT   equ 78F2h       ; repeat interval (08h)
DIRROW      equ 790Fh       ; file-menu selection row
DIRCOL      equ 7910h       ; file-menu column for the next name
SRXPTR      equ 78E7h       ; serial receive buffer pointer (buffer 7B00h)
SRXFLAGS    equ 78ECh       ; bit 7 = no more data
LPRBUF      equ 7938h       ; LPRINT line buffer (24 bytes)
LPRLEN      equ 796Bh       ; its length
TXSRCHFLG   equ 7E00h       ; TEXT search/replace state
TXSRCHSTR   equ 7E01h
TXREPLSTR   equ 7E12h
; old names of renamed IOCS entries (kept so existing code assembles)
EVALINT     equ FTOSINT
OPPOP       equ NUMLIT
EVALINIT    equ USINGSET
RUNPROG     equ PRTVALP
EXECSTMT    equ PRTVALNU
SAVEPTRS    equ USINGSAVE
RESTPTR     equ USINGREST
CLRCONT     equ USINGEND
BASRUN      equ RUNLOOP
TSTFLAG     equ PWCHECK
CALCLINE    equ SHOWANS
CALCANS     equ CONSTCALC
KEYDISP     equ MODEKEY
PRNHAND     equ BATTCHK2
KANAKEY     equ EDGETKEYD
BSAVE       equ TXTCSAVE
BLOAD       equ TXTCLOAD
BLOADV      equ TXTCLOADV

; ---------------------------------------------------------------- far-call vectors
; Routines outside bank 0 that have no IOCS entry. Each value is
; bank * 10000h + address. Call them with the FAR or FSTUB macros
; (g850mac.inc), or by hand:  CALL FARCALL / DEFB v >> 16 / DEFW v & 0FFFFh
; graphics, bank 0Dh / 0Eh (ch. 3.8, 3.9)
V_CIRCBLK   equ 0DFFC4h     ; CIRCLE from a 32-byte block at HL
V_PAINT     equ 0DFFC7h     ; PAINT: HL=x DE=y A=pattern 1-6
V_CIRCLE    equ 0DFFCAh     ; CIRCLE statement handler (IX = text - 1)
V_PAINTST   equ 0DFFCDh     ; PAINT statement handler
V_PSET      equ 0DFFD0h     ; point: HL=x DE=y
V_LINE      equ 0DFFD3h     ; line (HL,DE)-(GLINEX,GLINEY)
V_BOX       equ 0DFFD6h     ; rectangle outline
V_BOXF      equ 0DFFD9h     ; filled rectangle
V_LINEST    equ 0DFFE2h     ; LINE statement handler
V_GPRCOL    equ 0EFFA3h     ; one GPRINT column: A=dots at (GCURX,GCURY)
V_PSETST    equ 0EFFBEh     ; PSET statement handler
V_PRESETST  equ 0EFFC1h     ; PRESET statement handler
V_GCURST    equ 0EFFC4h     ; GCURSOR statement handler
V_GPRINTST  equ 0EFFC7h     ; GPRINT statement handler
V_LOCATEST  equ 02FF61h     ; LOCATE statement handler
V_POINT     equ 02FF52h     ; POINT: x on eval stack, y in X, EVALARGC=2 -> X = 1 / 0 / -1 (off screen)
; line editor key actions, bank 0Dh (ch. 3.10); they work on INBUF
V_EDINSCH   equ 0DFFDCh     ; insert char A if insert mode (Cy = 1 = done)
V_EDINSSTR  equ 0DFFDFh     ; insert BC bytes from HL if insert mode
V_EDCURMOVE equ 0DFFE5h     ; move the shown cursor from index (7F12h) to (EDCURIX)
V_EDBS      equ 0DFFE8h     ; BS
V_EDDEL     equ 0DFFEBh     ; DEL
V_EDTAB     equ 0DFFEEh     ; TAB to the next multiple of (7905h)
V_EDINS     equ 0DFFF1h     ; toggle insert mode (EDINSMODE bit 0)
V_EDRIGHT   equ 0DFFF4h     ; cursor right
V_EDLEFT    equ 0DFFF7h     ; cursor left
V_EDUP      equ 0DFFFAh     ; cursor up one screen row
V_EDDOWN    equ 0DFFFDh     ; cursor down one screen row
EDKEYCHR    equ 7906h       ; key/char for EDKEY (7907h = 0 for a plain char)
EDCURIX     equ 7924h       ; editor cursor index in INBUF (7925h end, 7926h limit, 7927h start)
EDINSMODE   equ 779Ah       ; bit 0 = insert mode
; statement handlers, bank 0Eh (IX = argument text - 1)
V_PASSST    equ 0EFF8Eh     ; PASS
V_POKEST    equ 0EFF91h     ; POKE (addresses >= 8000h skipped silently)
V_PIOPUTST  equ 0EFFB8h     ; PIOPUT
V_PIOSETST  equ 0EFFBBh     ; PIOSET
; banks 01h, 03h, 0Fh (ch. 9)
V_TOKLINE   equ 01FF34h     ; tokenise program-line text (as TOKENIZE)
V_OPENST    equ 01FF46h     ; OPEN statement handler
V_CLOSEST   equ 01FF49h     ; CLOSE statement handler
V_MEMCLR    equ 01FF70h     ; clear calculator memory M
V_CONSTCLR  equ 01FF85h     ; clear the CONST constant
V_LNUM2ASC  equ 01FF88h     ; IX = byte before hi,lo; IY = out-1
V_EDROWTAB  equ 01FF91h     ; C = row width -> row table 7913h
V_EDCURROW  equ 01FF94h     ; (EDCURIX) -> 792Ah row, 7929h column
V_DETOKBODY equ 01FF97h     ; tokenised IX+1 -> ASCII IY+1 (page)
V_NEWST     equ 01FFA3h     ; NEW statement handler
V_TXTCLR    equ 03FF9Ah     ; empty the TEXT area without asking
V_RDIRFIRST equ 03FF9Dh
V_RFILEBROWSE equ 03FFA0h
V_RKILLMENU equ 03FFA3h
V_RSAVEMENU equ 03FFA6h
V_RINITMENU equ 03FFA9h
V_GETCHRU   equ 03FFACh     ; menu key input, letters upper case
V_FERRMSG   equ 03FFAFh     ; A = error, C = row: file/I-O message, waits for CLS
V_CONTRAST  equ 03FFB2h
V_FILEBROWSE equ 03FFC4h    ; file list; B = 0 view, 1 load
V_FKILLMENU equ 03FFC7h
V_TXTPRINT  equ 03FFCAh
V_TXTLPRINT equ 03FFCDh
V_TXTDELMENU equ 03FFD0h
V_FSAVEMENU equ 03FFDCh     ; File > Save (TEXT mode only)
V_TEXTKEY   equ 03FFE2h
V_CASLMODE  equ 03FFE5h
V_STATKEY   equ 03FFE8h
V_MONST     equ 03FFEBh     ; MON statement
V_FILESLIST equ 03FFEEh     ; = IOCS FILESMENU BDF9
V_CONVMENU  equ 03FFF7h
V_SIOMENU   equ 03FFFAh
V_CMTMENU   equ 03FFFDh     ; unreachable in this ROM
V_DATEMPTY  equ 0FFFCDh     ; Z if the selected file is an empty DAT file
V_FSIZESTR  equ 0FFFD0h     ; file size as 5 digits
V_RFILEMENU equ 0FFFD3h
V_TEXTMENU  equ 0FFFD6h     ; TEXT editor main menu (never returns)
V_SPOUTST   equ 0FFFD9h
V_SPINPST   equ 0FFFDCh
V_LCOPYST   equ 0FFFDFh
V_TXREPLACE equ 0FFFE2h
V_TXFINDNEXT equ 0FFFE5h
V_TXSRCHREDRAW equ 0FFFE8h
V_TXSRCHEND equ 0FFFEBh
V_HDCOPYST  equ 0FFFEEh
V_TEXTLOOP  equ 0FFFF1h
V_USINGST   equ 0FFFF4h     ; USING statement -> USING_FLG..
V_USINGSAVE equ 0FFFF7h
V_USINGFMT  equ 0FFFFAh
V_HDCOPY    equ 0FFFFDh
; sound (ch. 4)
V_BEEP      equ 0EFF9Ah     ; A=tone, BC=cycles, DE=count; BREAK stops it, Cy always 0
V_BEEPST    equ 0EFF97h     ; BEEP statement handler
; math, bank 13h (ch. 5): X = f(X), packed BCD
V_CUR       equ 13FF5Eh     ; cube root
V_SQU       equ 13FF61h     ; x^2
V_RCP       equ 13FF64h     ; 1/x
V_TEN       equ 13FF67h     ; 10^x
V_HYP       equ 13FF6Ah     ; sinh..atanh, token in HYPTOKEN
V_FACT      equ 13FF6Dh     ; x!
V_ATN       equ 13FF70h
V_ACS       equ 13FF73h
V_ASN       equ 13FF76h
V_TAN       equ 13FF79h
V_COS       equ 13FF7Ch
V_SIN       equ 13FF7Fh
V_SQR       equ 13FF82h
V_MDF       equ 13FF85h     ; round to the USING format
V_CUB       equ 13FF88h     ; x^3
V_EXP       equ 13FF8Bh
V_LOG       equ 13FF8Eh     ; log10
V_LN        equ 13FF91h
V_POWSTK    equ 13FF94h     ; X = (stack top) ^ X, pops
V_DIVSTK    equ 13FF97h     ; X = (stack top) / X, pops
V_MULSTK    equ 13FF9Ah     ; X = (stack top) * X, pops
V_SUBP      equ 13FF9Dh     ; X = Y - X
V_CALCOP    equ 13FFA3h     ; X = Y op X, op char in CALCOP
; functions and operators, bank 02h (ch. 5)
V_ABS       equ 02CAF1h
V_INT       equ 02CABEh
V_SGN       equ 02D674h
V_DEG       equ 02C0F9h     ; dd.mmss -> degrees
V_RND       equ 02C14Ah
V_REC       equ 02C17Eh     ; EVALARGC = 2; results also in variables Y and Z
V_POL       equ 02C197h
V_NOT       equ 02D5FEh
V_AND       equ 02D61Dh     ; (stack top) AND X, pops
V_OR        equ 02D614h
V_XOR       equ 02D66Bh
V_MOD       equ 02FC16h
V_IDIV      equ 02FBD7h     ; integer division \
V_LT        equ 02D6C3h     ; comparisons: X = -1 (true) / 0
V_GT        equ 02D760h
V_GE        equ 02D6AAh
V_LE        equ 02D68Fh
V_NE        equ 02D7DFh     ; "=" is the IOCS entry OPEQ
; strings, bank 02h (ch. 5)
V_ASC       equ 02F431h
V_VAL       equ 02F35Dh
V_LEN       equ 02F44Dh
V_CHR       equ 02F452h     ; result in STRBUF
V_STR       equ 02F4BCh     ; STR$
V_HEX       equ 02F664h     ; HEX$
V_LEFT      equ 02F53Dh     ; LEFT$(stack top, X), EVALARGC = 2
V_RIGHT     equ 02F5AFh
V_MID       equ 02F565h     ; EVALARGC = 3
V_CONCAT    equ 02C000h     ; (stack top) + X, strings adjacent

; ---- remaining bank vectors (chapter 10) ----
; bank 01h
V_LISTST    equ 01FFA9h  ; LIST statement (PRO mode)
V_LLISTST   equ 01FFACh  ; LLIST statement
V_RENUMST   equ 01FFB2h  ; RENUM statement (PRO mode)
V_DELETEST  equ 01FFB5h  ; DELETE statement (PRO mode)
V_KEYHALT   equ 01FFBBh  ; HALT until a key (or other) interrupt
V_TRONST    equ 01FFBEh  ; TRON statement: 7F36h bit 2 = 1
V_TROFFST   equ 01FFC1h  ; TROFF statement: 7F36h bit 2 = 0
V_DIMST     equ 01FFC4h  ; DIM statement handler
V_LPRTEXT   equ 01FFC7h  ; IX = text - 1 (0Dh end) -> printer
V_TOBASIC   equ 01FFCDh  ; = BASMODE without the bank switch
V_LPRINTST  equ 01FFDFh  ; LPRINT statement
V_NUMCOPY   equ 01FFE8h  ; HL = text, DE = out: copy an integer literal
; bank 02h
V_DMS2DEG   equ 02FEE3h  ; dd.mmss -> degrees (raw)
V_DEG2DMS   equ 02FEE6h  ; degrees -> dd.mmss (raw)
V_DMSFN     equ 02FEE9h  ; DMS function (02:C11B)
V_CALLR     equ 02FEFBh  ; call (7F18h) with port 19h bit 6 set
V_DEGFN     equ 02FF04h  ; DEG function (02:C0F9)
V_APPLYOP   equ 02FF13h  ; X = op A (stack top, X)
V_PRTVALF   equ 02FF16h  ; PRTVAL, format in 7F0Eh/7F0Fh/7F3Ch/7F3Dh
V_HEXMANT   equ 02FF1Fh  ; hex-digit mantissa in X -> number
V_ASSIGN    equ 02FF22h  ; evaluate at IX+1 and store into variable IY+1
V_MANTRND   equ 02FF37h  ; round X mantissa to 11-A digits
V_RANDOMST  equ 02FF3Dh  ; RANDOMIZE statement
V_DEGREEST  equ 02FF40h  ; DEGREE statement
V_RADIANST  equ 02FF43h  ; RADIAN statement
V_GRADST    equ 02FF46h  ; GRAD statement
V_WAITST    equ 02FF49h  ; WAIT statement
V_OUTST     equ 02FF5Bh  ; OUT statement
V_LETST     equ 02FF6Dh  ; LET statement handler
V_RESTOREST equ 02FF82h  ; RESTORE statement
; bank 04h
V_ROMAKANA  equ 04FFD6h  ; romaji -> kana
V_FILESST   equ 04FFEBh  ; FILES statement handler
V_LOADST    equ 04FFEEh  ; LOAD statement handler
V_LFILESST  equ 04FFF7h  ; LFILES statement handler
; bank 05h
V_ASMMENU   equ 05FFFDh  ; assembler menu (never returns)
; bank 08h
V_CMALLOC   equ 08FFEEh  ; C runtime malloc
V_CFREE     equ 08FFF1h  ; C runtime free
V_CMENU     equ 08FFFAh  ; C menu loop (never returns)
; bank 10h
V_CPSET     equ 10FFE8h  ; C pset(x,y,mode)
V_CPRESET   equ 10FFEBh  ; C preset(x,y)
V_CLINE     equ 10FFEEh  ; C line(x1,y1,x2,y2,mode,mask,type)
V_CPOINT    equ 10FFF1h  ; C point(x,y)
V_CGCURSOR  equ 10FFF4h  ; C gcursor(x,y)
V_CGPRINT   equ 10FFF7h  ; C gprint(hexstring)
; bank 12h
V_DMSCHK    equ 12FFE8h  ; Cy = 1 if X (dd.mmss) is out of range (>= 10000)
V_DMSNORM   equ 12FFEBh  ; carry ss/mm >= 60 in X, round to 10 digits
V_VDEG      equ 12FFF4h  ; VDEG: X = descriptor of DMS text -> X degrees
V_DMSSTR    equ 12FFF7h  ; DMS$: X degrees -> X = descriptor of d°m's" text
V_DMSSHOW   equ 12FFFAh  ; show X (dd.mmss) as d°m's" like the calculator
; bank 15h
V_PASMMSG   equ 15FFDFh  ; "Assembling..." on row 5, BUSY on
V_PDISMSG   equ 15FFE2h  ; "Disassembling..."
V_PREADMSG  equ 15FFE5h  ; "Reading... nnnnnwords", DE = count
V_PLOADMSG  equ 15FFE8h  ; "Loading...  nnnnnwords", DE = count
V_PDELASK   equ 15FFEBh  ; "TEXT DELETE OK? (Y)": Cy = 0 if Y/y
V_PICMODE   equ 15FFEEh  ; PIC assembler/loader menu (never returns)
V_PICINIT   equ 15FFF1h  ; 7734h = 0100h, 7732h = 7736h = 0
V_PICCLR    equ 15FFF4h  ; 7732h = 7736h = 0
; RAM
RNDSEED     equ 7A78h    ; RND seed, 8-byte BCD
TICKCNT     equ 7A9Ch    ; 2-byte BCD tick counter
CRESULT     equ 7C3Ah    ; C function return value
; more bank vectors (chapter 10, second tables)
V_LNINPUTST equ 01FF0Eh  ; LNINPUT #n, var$
AUTOSIG     equ 0040h    ; autostart signature "MACHINE LANGUAGE" (16 bytes), see AUTOSTART macro
AUTOJP      equ 0050h    ; autostart JP addr (C3 lo hi), entered when the signature is present
V_AUTOSTART equ 01FF23h  ; RUN-prompt autostart check: "MACHINE LANGUAGE"+C3h at 0040h -> JP 0050h
V_EDSHOWAT  equ 01FF26h  ; (7F3Ah) line -> INBUF + screen at (792Bh)
V_DELLNRANGE equ 01FF2Ch  ; DELETE body, no PRO-mode/password check
V_INPUTST   equ 01FFDCh  ; INPUT statement
V_BASENLOAD equ 04FFD1h  ; load the BASE-N BASIC program

; ---- BASIC function and operator tokens for BFN / BFNN (APPLYOP 02:FF13)
; string functions drop the $: TK_MID = MID$, TK_DMSS = DMS$. Operators that
; are plain characters ('+', '-', '*', '/', '^', '\\', '<', '=', '>') need no name.
TK_MDF     equ 80h
TK_REC     equ 81h
TK_POL     equ 82h
TK_TEN     equ 86h
TK_RCP     equ 87h
TK_SQU     equ 88h
TK_CUR     equ 89h
TK_HSN     equ 8Ah
TK_HCS     equ 8Bh
TK_HTN     equ 8Ch
TK_AHS     equ 8Dh
TK_AHC     equ 8Eh
TK_AHT     equ 8Fh
TK_FACT    equ 90h
TK_LN      equ 91h
TK_LOG     equ 92h
TK_EXP     equ 93h
TK_SQR     equ 94h
TK_SIN     equ 95h
TK_COS     equ 96h
TK_TAN     equ 97h
TK_INT     equ 98h
TK_ABS     equ 99h
TK_SGN     equ 9Ah
TK_DEG     equ 9Bh
TK_DMS     equ 9Ch
TK_ASN     equ 9Dh
TK_ACS     equ 9Eh
TK_ATN     equ 9Fh
TK_RND     equ 0A0h
TK_AND     equ 0A1h
TK_OR      equ 0A2h
TK_NOT     equ 0A3h
TK_PEEK    equ 0A4h
TK_XOR     equ 0A5h
TK_INP     equ 0A6h
TK_PIOGET  equ 0A8h
TK_POINT   equ 0ADh
TK_PI      equ 0AEh
TK_FRE     equ 0AFh
TK_EOF     equ 0B0h
TK_LOF     equ 0B2h
TK_NCR     equ 0B6h
TK_NPR     equ 0B7h
TK_CUB     equ 0BFh
TK_MOD     equ 0C6h
TK_FIX     equ 0C7h
TK_ASC     equ 0D0h
TK_VAL     equ 0D1h
TK_LEN     equ 0D2h
TK_VDEG    equ 0D3h
TK_INKEY   equ 0E9h
TK_MID     equ 0EAh
TK_LEFT    equ 0EBh
TK_RIGHT   equ 0ECh
TK_CHR     equ 0F0h
TK_STR     equ 0F1h
TK_HEX     equ 0F2h
TK_DMSS    equ 0F3h
TK_GE     equ 61h     ; >=
TK_LE     equ 62h     ; <=
TK_NE     equ 63h     ; <>
TK_PLUS1  equ 64h     ; unary +
TK_NEG    equ 65h     ; unary -
V_NCR       equ 02D89Dh     ; NCR(stack top, X), EVALARGC = 2
V_NPR       equ 02D896h     ; NPR(stack top, X), EVALARGC = 2
