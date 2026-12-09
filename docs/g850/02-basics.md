# 2. Basics: memory, banks and calling the ROM

This chapter covers what every program needs before it calls a ROM routine:
- where custom code lives;
- how the ROM banks are mapped;
- how to call code in another bank;
- how routines report errors;
- how far each statement of this guide is verified.

## 2.1 Memory map seen by a program

The Z80 sees 64 KB: 32 KB of RAM at 0000h–7FFFh, and ROM at 8000h–FFFFh. The RAM is shared between your program, the user's files and BASIC program, and the system.

Some boundaries move: they depend on how much memory the USER area, the files, the BASIC program and the variables take. The ROM keeps each one in a 16-bit **pointer** stored in the system work area. In this guide, **(nnnnh)** means "the address stored at nnnnh" (a word, low byte first), not the address nnnnh itself. For example, **(7FFEh)** is the word at 7FFEh–7FFFh, and that word is 2000h when the USER area is 0100h–1FFFh. A range written (79E3h)+1 … (79FCh)−1 therefore runs from the value stored at 79E3h, plus 1, to the value stored at 79FCh, minus 1.

From the bottom up:

| Range | Contents | On `build/user.ram` |
|---|---|---|
| 0000h–003Fh | Restart and interrupt vectors: 0000h `JP BFF4h` (the restart entry; never jump there to exit, see 2.2), RST 08h–28h hold `RET`, 0030h `JP BD03h` (RST 30h shows the registers), 0038h `JP BC37h` (the interrupt handler) | |
| 0040h–0052h | Autostart signature `MACHINE LANGUAGE` and the jump after it (AUTOSIG, AUTOJP; only used for autostart, [macros: leaving the program](macros.md#leaving-the-program)) | empty |
| 0100h … (7FFEh)−1 | **Machine-code (USER) area**, reserved with the monitor command `USER`. Your program goes here. It is empty when (7FFEh) = 0100h | 0100h–1FFFh |
| (7FFEh) … (79E3h) | RAM-disk files, then the TEXT area (the text editor's lines), then the BASIC program, packed upward with no gaps. Each part has its own pointer: FILETOP (7FFEh), DATSTART (77B9h), TEXTSTART (7973h), TEXTEND (7975h), BASSTART (79E1h), BASEND (79E3h). Chapter 6.1 has the details | 2000h–201Ch (no files, empty TEXT area, no program) |
| (79E3h)+1 … (79FCh)−1 | **Free memory**, (79FCh) − (79E3h) − 1 bytes. The files and program grow up into it, the variables grow down into it | 201Dh–76FFh (56E3h bytes) |
| (79FCh) … 76FFh | Named BASIC variables (AB, X1$, arrays), growing downward from 76FFh. VARBOTTOM (79FCh) = 7700h when there are none | none |
| 7700h–7FFFh | **System work area**. Fixed variables A–Z at 7800h–78CFh (Z at 7800h, A at 78C8h, 8 bytes each); bank shadow 7900h; input buffer 7C00h; tokenised line 7D00h; string buffer 7E00h; math registers X 7F10h, Y 7F18h; the stack, which starts below 7FFEh (`LD SP,7FFEh`) and grows down; the pointer (7FFEh) itself at 7FFEh–7FFFh. `inc/g850.inc` names these addresses | |
| 8000h–BFFFh | ROM bank 0, always mapped. It holds the IOCS jump table at BB2Fh–BFFCh (chapter 2.3) | |
| C000h–FFFFh | One of the 22 ROM banks 00h–15h, chosen through port 69h. The number of the bank currently mapped is kept in **7900h** (chapter 2.4) | |

Values in the last column were read by `examples/asm/exf_layout.asm`, which runs on the snapshot the examples use.

`USER1FFF` in the monitor reserves 0100–1FFF; the routine behind it is bank 3 `EFDCh`. The examples in this guide are assembled at 0100h and run on a snapshot with exactly that reservation (`build/user.ram`).

## 2.2 Starting a program: what it receives

[Chapter 1](01-running-programs.md) loads a program into the USER area and starts it. This section gives what the program receives when it starts.

What the program receives on entry (tested, details in chapter 4):

| Started by | Registers on entry | Notes |
|---|---|---|
| BASIC `CALL [#bank,]addr` | HL = DE = addr, A = bank (1 unless `#n`), BC = 0, IX = the last character of the address in the statement (7D04h for `CALL 256` typed in RUN mode), IY = 7C08h, SP = 7FF8h | The ROM saves IX in 79B5h/79B6h and restores it itself; leave those bytes alone and return with SP unchanged. Cy is cleared on return, so a routine cannot report a BASIC error this way. |
| Monitor `G100` | HL = addr, A = BC = DE = 0, IX = 7C05h, IY = 7C03h, SP = 7FF6h, bank 3 mapped | `RET` goes back to the monitor (03:F314h), which removes the breakpoints. |

To leave a program without returning, `JP BD48h` (BASMODE) gives a clean RUN-mode `>` prompt. **Do not jump to 0000h or BFF4h**: that is the restart entry. Unless the power-off marker is present, it shows "MEMORY CLEAR O.K.?", and answering Y erases memory.

## 2.3 Calling routines in bank 0

Everything in 8000–BFFF is always mapped, so the IOCS jump table can be called directly:

```asm
        ld      a, 'A'
        ld      de, 0102h       ; row 1, column 2
        call    PUTCHR          ; BE62h
```

Each entry of the table (BB2F–BFFC) is either a 3-byte `JP` to bank-0 code (four entries, BCA3h, BCA9h, BCACh and BCAFh, are `CALL`s instead) or a 6-byte far-call stub into another bank, so a `CALL` to any entry works. The slots are stable entry points. The addresses they lead to inside bank 0 are internal and may differ on other ROM versions.

## 2.4 Calling routines in other banks: far calls

Most of BASIC lives in other banks: the math in banks 02h and 13h, graphics in 0Dh and 0Eh, much of the interpreter (PRINT, for example) in 01h, the TEXT editor in 0Fh. Reach them through a trampoline. Write a three-line **stub** and call the stub:

```asm
sqr:    call    FARCALL         ; BB6Bh (= JP 93CBh)
        defb    13h             ; bank
        defw    0FF82h          ; address in that bank
        ...
        call    sqr             ; behaves like a direct call to 13:FF82h
```

The trampoline does five things, in order:
1. reads the bank and address after the `CALL`;
2. saves the current bank (7900h);
3. maps the new bank and updates 7900h;
4. runs the routine;
5. restores the previous bank, then returns to the **caller of the stub**.

Registers pass through unchanged in both directions, so whatever the target returns in AF, BC, DE and HL (flags included) reaches your code. The target sees the trampoline's own return frame on the stack, so routines that read arguments from the stack cannot be called this way.

| Trampoline | Use it as | Notes (BB6Bh tested by `ex_farcall.asm`; all three checked on the emulator with SQR 2 and SQR −2: same result, registers and flags) |
|---|---|---|
| FARCALL **BB6Bh** → 93CBh | `CALL BB6Bh / DEFB bank / DEFW addr` | The standard one. Use this |
| FARCALL2 BB3Bh → BAF0h | same | Inlined variant used inside the ROM. Same behaviour |
| FARCALL3 BC85h → B1B9h | same | Reads the current bank from port 69h instead of 7900h. Uses EXX and EX AF internally, so **AF′ BC′ DE′ HL′ are destroyed**. Output registers come back from the target unchanged, just as with BB6Bh |

Example: `examples/asm/ex_farcall.asm` computes SQR 2 in bank 13h and prints it with PRTVAL.

### Reading ROM data in another bank

To read tables in a bank (fonts, constants, keyword lists), switch the bank yourself:

```asm
        di
        ld      a, (7900h)      ; save the current bank
        push    af
        ld      a, 04h
        ld      (7900h), a      ; keep the shadow in sync
        call    SETBANK         ; BB4Ah: maps bank A (does NOT write 7900h)
        ...                     ; read C000-FFFF
        pop     af
        ld      (7900h), a
        call    SETBANK
        ei
```

Keep interrupts off while another bank is mapped, and keep 7900h correct: the interrupt handler and the trampolines restore banks from it. SETBANK also clears the upper nibble of port 19h, which maps 8000–BFFF back to internal ROM. Do not jump into the ROM while you have a foreign bank mapped unless the routine expects it. Example: `examples/asm/ex_bankread.asm` copies the font pattern of `A` from bank 04h.

## 2.5 Register and flag conventions

- **Registers.** Assume a ROM routine destroys AF, BC, DE and HL unless the routine's entry in this guide says otherwise. Many also use the alternate set (BC′ DE′ HL′), so never keep values there across a ROM call. IX is used as a text pointer by the parsers and the evaluator. IY is used by the variable and memory routines.
- **Errors.** A routine that can fail returns **Cy = 1**, with the BASIC error number (BCD) in **7F34h**. The core bank-0 math routines also return it in A, but the bank-13 functions do not (SQR −2 returns A = 01h), so always read 7F34h. ERRDISP (BE08h) prints `ERROR nn` exactly as BASIC does. Example: `examples/asm/ex_error.asm`.

  | Code | Meaning | Code | Meaning |
  |---|---|---|---|
  | 10h | syntax | 21h | division by zero |
  | 20h | overflow | 22h | illegal operation (SQR −1, LN 0, …) |
  | 33h | value out of range | | |

  [Appendix A](A-errors.md) has the full error list; chapter 5.3 lists the math errors.
- **Numbers.** The math routines work on 8-byte BCD numbers in RAM registers: X = 7F10h, Y = 7F18h, Z = 7F20h, W = 7F28h. The format and the two calling conventions (packed and unpacked) are in chapter 5.
- **Interrupts.** The ROM runs in IM 1, and the handler at 0038h → BC37h services the keyboard, the 1-second timer and the UART. Routines that wait for keys or time use `HALT`, so interrupts must be enabled when you call them.
- **Stack.** The stack sits near the top of RAM (7FFxh). ROM routines need some stack depth; the deepest ones seen (the evaluator and the file routines) use a few dozen bytes. Do not move SP below your own data.

## 2.6 How far each statement is verified

Each routine, variable and port in this guide has a status, in the summary tables and in the entries:

| Status | Meaning |
|---|---|
| **tested** | Run on the real ROM image, in rt850, an emulator of the PC-G850VS that runs the ROM's own code. Most were run by one of the guide's example programs (named in the entry), which the repository's checks run again each time. Others were run by a direct probe: **tested (raw)** marks a routine called by hand on the emulator, with no example program, and `research/tools/mathtest.py` runs the math routines on hundreds of random cases. |
| **read from code** | Described from the disassembly only, not run. |
| **unverified**, **probable**, **guess** | Partly understood: the name or the behaviour may be wrong. |

"Preserved" and "destroyed" registers marked tested were checked by loading test values into every register before the call.

The emulator models the LCD, the keyboard matrix, the 1-second timer and the banks, and logs every port write. It has no serial port, printer, cassette or 11-pin device, so the routines that drive them are tested only as far as the port writes, the settings and the error returns go ([chapter 6](06-memory-files-io.md)). Nothing in this guide was run on a real machine unless its entry says so; the emulator runs the same ROM code, but not the hardware's exact timing.

How the examples are run and checked, and how to test a program of your own the same way, is in [The kit's tools](tools.md#testing-on-rt850-g850testpy-and-runexpy) (or `pocket test`).

## 2.7 The include files and helper macros

The include files are in the kit's `inc/` folder, and in the `inc/` of every project `pocket new` makes. Pass `-Iinc` to the assembler (the tools do):

| File | Contents |
|---|---|
| `g850.inc` | Constants only (EQUs), so include it first. It contains every IOCS entry by name (`PUTSTR`, `GETCHR`, `FARCALL`, …), RAM variables (`REG_X`, `ERRCODE`, `PRTCOL`, `GMODE`, `BASEND`, …), I/O ports (`P_BANK`, `P_LCDCMD`, …), graphics modes `GM_xxx`, key codes `K_xxx`, character codes `CH_xxx`, error codes `E_xxx` ([Appendix A](A-errors.md)), file-header offsets `F_xxx`, the far-call vectors `V_xxx`, and BASIC's function tokens `TK_xxx` (for BFN). Generated by `research/tools/mkinc.py` from `research/csv/iocs_names.csv` and `research/tools/g850_extra.inc`. |
| `g850mac.inc` | Macros (z88dk-z80asm `MACRO`/`ENDM`). They produce no code until used. |
| `math.inc` | Code, not macros: the far-call stubs `FN_xxx` for the math routines outside bank 0 (built with FSTUB), and the subroutines PUSHX, PRINTX, PRINTS, LOADX and STRX. Include it at the end of the program, after the final RET (chapter 5). |

A far-call vector holds the bank in its upper byte, `bank × 10000h + address`; for example `V_SQR equ 13FF82h` and `V_LINE equ 0DFFD3h`. The FAR and FSTUB macros split it.

```asm
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        CLRSCR
        PRINTAT 0, 0, "HELLO"
        GINIT   GM_SET
        GLINE   0, 47, 143, 8
        EVALSTR "SQR 2"         ; X = 1.414213562
        ret
```

| Macro | Expands to | Notes |
|---|---|---|
| `FAR v` | an inline far call to vector v | 11 bytes; registers and flags pass both ways |
| `label: FSTUB v` | `CALL FARCALL / DEFB bank / DEFW addr` | a stub; `CALL label` costs 3 bytes per use |
| `MAPBANK n` … `UNMAPBANK` | DI, save 7900h, map bank n … restore, EI | to read ROM data; pushes one word in between |
| `CLRSCR` | RPTCHR with 144 spaces from 0,0 | clears the screen without touching the print position; the CLS routine (BDABh) also works, with IX on the byte before a 0Dh (chapter 3.9) |
| `PRINTAT row, col, "text"` | PUTSTR on an inline string | wraps and scrolls like PUTSTR |
| `PUTCAT row, col, char` | PUTCHR | keeps DE |
| `GINIT mode` | GMODE = mode, GPATTERN = FFFFh | needed once: the boot pattern 0 draws nothing |
| `GPSET x, y` / `GLINE x1,y1,x2,y2` / `GBOX …` / `GBOXF …` | the bank 0Dh primitives | signed coordinates, clipped |
| `GPOINT x, y` / `GPOINTHL` | BASIC POINT (02:FF52) | A = 1 set, 0 clear, FFh off screen |
| `GPAINT x, y, pattern` | PAINT, pattern 1–6 | Cy = 1 if fewer than 1440 bytes are free |
| `GSTMT v, "args"` | a BASIC statement handler on argument text | e.g. `GSTMT V_CIRCLE, "(72,24),20"` |
| `SOUND tone, cycles, count` | BEEP core 0E:FF9A | BREAK stops it; Cy is always 0 (read port 1Fh bit 7) |
| `LDX addr` / `STX addr` | copy 8 bytes into / out of X (7F10h) | |
| `EVALSTR "expr"` | TOKENIZE into 7D00h, then EVAL | result in X; Cy = 1 and ERRCODE on error |
| `WAITCHAR` / `WAITKEYCODE` / `WAITRELEASE` | GETCHR with mode keys locked / GETKEY / INKEY loop | character or key code in A |
| `INPUTLINE row` / `INPUTNUM row` | line editor (INPROMPT, EDGETKEY, EDKEY), then TOKENIZE + EVAL | text in 7C00h / value in X; Cy = 1 on BREAK or error |
| `PRINTNUM` / `PRINTINT` / `PRINTUINT` / `PRINTHEX8` / `PRINTHEX16` `row, col` | STR$ of X / of HL signed / unsigned; hex of A / HL | |
| `TOBASIC` | `JP BASMODE` | the safe exit; never returns |

The table above lists the everyday macros. `g850mac.inc` has more, each documented in [Helper macros](macros.md):
- calling BASIC's functions and operators on X: `FNBEGIN`, `FNARG`, `BFN`, `BFNN`, `LDXSTR` ([macros: numbers and expressions](macros.md#calling-basic-functions-fnbegin-fnarg-bfn-bfnn-ldxstr));
- running code by itself each time BASIC shows its RUN-mode prompt: `AUTOSTART`, `AUTOSTOP` ([macros: leaving the program](macros.md#autostart-addr--autostop));
- reading the arguments of BASIC's `CALL` and returning values: `ARGINT`, `ARGUINT`, `ARGNUM`, `ARGSTR`, `ARGXY`, `ARGARRAY`, `RETNUM`, `RETSTR`, `RETARRAY`, `STXVAR`; and running a BASIC subroutine: `BGOSUB` ([macros: arguments of BASIC CALL and return values](macros.md#arguments-of-basic-call-and-return-values)).

Unless a macro's notes say otherwise, it destroys AF, BC, DE and HL, like the routine it calls. **[Helper macros](macros.md) documents each macro in detail, with a tested example for each group.** `examples/asm/ex_macros.asm` also runs the macros of the table above from FAR to EVALSTR, except GPOINT, in one program.

## Examples in this chapter

| File | Shows |
|---|---|
| `ex_hello.asm` | clear the screen (RPTCHR) and print a string (PUTSTR) |
| `ex_farcall.asm` | far call to SQR in bank 13h, PRTVAL formatting |
| `ex_bankread.asm` | switching banks yourself to read ROM data |
| `ex_error.asm` | the Cy / 7F34h error convention and ERRDISP |
| `ex_waitkey.asm` | GETCHR with a queued key |
| `ex_waitsec.asm` | WAITSEC with the 1 s timer |
| `ex_macros.asm` | the macros FAR … EVALSTR of g850mac.inc (except GPOINT) in one program |
