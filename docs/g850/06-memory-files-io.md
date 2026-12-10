# 6. Memory, BASIC program, RAM-disk files and 11-pin I/O

This chapter covers:
- the RAM areas between the machine-code area and the system work area, and the pointers that delimit them;
- the routines that open and close gaps in that memory (MEMINS, MEMDEL) and how the monitor `USER` command uses them;
- BASIC program lines: finding, walking, listing, tokenising, inserting and deleting them;
- RAM-disk files: the header format, creating, opening, reading, writing, saving, deleting;
- the printer, the legacy 11-pin serial port, the G850V USART, Intel HEX transfer and the cassette routines.

RAM-disk files live in RAM, so the emulator runs them completely and every file routine below is tested. The emulator has **no** printer, serial or cassette device. For those routines this chapter gives what the code does, and tests only what can be seen without a device: port writes, settings bytes and the error returns.

Constants used below (area pointers, header offsets, file-control blocks, serial settings) are defined in `inc/g850.inc`.

The status of each routine (tested, read from code, …) is explained in [2.6](02-basics.md#26-how-far-each-statement-is-verified).

| Address | Name | Purpose | Status |
|---|---|---|---|
| BD3C | MEMINS | open a gap of BC bytes at HL, fix all area pointers | tested |
| BDC9 | MEMDEL | delete BC bytes at HL, fix all area pointers | tested |
| BF97 | OPENGAP | turn all free memory into a buffer in front of the BASIC area | tested |
| BF9D | CLOSEGAP | remove that buffer | tested |
| BF49 | MEMCHK | compare IY with the BASIC end pointer | tested |
| BF5B | LINEFIND | find a BASIC line by number | tested |
| BF61 | LINEFNDHL | same, starting at HL | tested |
| BD7B | NEXTLINE | move the line pointer to the next line | tested |
| BC67 | PREVLINE | last line at or before the line pointer | tested |
| BD6F | LISTLINE | detokenise a line into 7C00h | tested |
| BEE3 | TOKENIZE | turn BASIC text into tokens | tested |
| BEE9 | TOKTXT | keyword text of a token | tested |
| BB3E | DELLINES | delete a range of lines | tested |
| BDA5 | BAS2TXT | copy the BASIC program into the TEXT area | tested |
| BD9F | TXT2BAS | turn the TEXT area into the BASIC program | tested |
| BCF1 / BCF7 | CLRBAS / CLRTXT | ask "BASIC / TEXT DELETE OK? (Y)" (no deleting) | tested |
| BC07 | FINIT | create (or re-initialise) a DAT file | tested |
| BC13 | FOPEN | open a DAT file as #2 or #3 | tested |
| BC19 | FGETC | read a byte | tested |
| BB5F | FPEEKC | look at the next byte without reading it | tested |
| BC1F | FPUTC | write a byte | tested |
| BC25 | FCLOSE | close a file | tested |
| BC2B | FEOF | end-of-file test | tested |
| BC31 | FLOF | free bytes in an open file | tested |
| BDCF | FILESAVE | save the BASIC program as a .BAS file | tested |
| BDBD | FILEKILL | delete a file by name | tested |
| BDC3 | FILEALLDEL | delete all files of one list | tested (raw; through RFINITQ in chapter 7) |
| BDD5 / BDB7 / BDB1 | DIRFIRST / DIRNEXT / DIRPREV | file-menu list buffer at 7E00h | tested (chapter 7) |
| BD60 | ISFNCHR | is A a valid file-name character? | tested |
| BDDB | FILELOADS | load the selected BAS file into the BASIC area | tested |
| BC01 | FLOADTXT | load the selected DAT file into the TEXT area | tested |
| BEB3 / BEAD | PRTOPEN / PRTINIT | CE-126P style printer handshake | tested (no printer) |
| BDE1 | PRTLINE | print 24 characters from 7F10h | tested (no printer) |
| BCB2 / BF25 / BF1F | PRTBYTE / LPTSTR / LPTCRLF | raw printer byte output | tested (port writes only) |
| BD81 | LPRWAIT | wait while the printer is busy | tested (not busy) |
| BCE8 / BCEB | OPENSR / CLOSSR | open / close the legacy 11-pin serial port | tested (port writes) |
| BFAF / BFB2 | WRASR / WSTSR | legacy serial: send a byte / a string | tested (BREAK path; WSTSR raw) |
| BCDF / BCE2 / BCE5 / BFAC / BD15 | RDBSR0 / RDBSR1 / RDBSR2 / RDASR / LRDSR | legacy serial receive | RDBSR0, RDASR tested (no data); others read from code |
| BD18 / BCEE | SRBINIT / ADCRLF | receive-buffer reset / line end | tested |
| BBF5 / BBFB | SIOOPEN / SIOCLOSE | G850V USART open / close | tested (no USART) |
| BBE9 / BBEF / BB59 / BB65 | SIOPUT / SIOGET / SIOPEEK / SIOPEEKW | USART byte I/O | SIOPUT, SIOPEEKW tested (error paths; SIOPEEKW in chapter 7); SIOGET, SIOPEEK read from code |
| BB53 | SIOERR | driver error code to BASIC error | tested |
| BFC4 | SIOINIT | serial (and other system) defaults | tested |
| BE0B / BE11 | HEXSEND / HEXRECV | Intel HEX over the legacy serial port | HEXSEND record and BREAK tested; HEXRECV read from code |
| BD27 / BD1B / BD8D / BD93 | CSAVE / CLOAD / TXTCSAVE / TXTCLOAD | cassette (BASIC program / TEXT lines as ASCII) | see chapter 7 |

Entries for the same devices that are documented in other chapters:

| Address | Name | Purpose | Chapter |
|---|---|---|---|
| BC91 / BC97 / BD87 | PINSET / PINGET / PINRESET | drive and read the 11-pin lines directly | 4 |
| BD51 | IORESET | close files #2/#3 and the 11-pin channels | 7.3 |
| BB44 / BBDD / BBE3 | COMISOPEN / COMEOF / UARTEOF | COM channel state and EOF tests | 7.3 |
| BFA9 / BFA3 | RDPEEK / RDSKIP | legacy serial receive buffer: peek / drop a byte | 7.3 |
| BB2F | SIOPWROFF | serial shutdown before power-off | 7.3 |
| BD75 / BDFF / BD4B / BE05 | LPRLINE / PRTLIST / LPRSTR / PRTFLUSH | printing built on PRTLINE | 7.3 |
| BBA4 | HDCOPY | screen hard copy to a dot printer | 7.3 |
| BC0D | FSAVETXT | write the TEXT area into a DAT file | 7.2 |
| BD69 | RFINITQ | "ARE YOU SURE? (Y)", then FILEALLDEL | 7.2 |
| BDF9 | FILESMENU | the BASIC FILES browser | 7.2 |
| BD21 / BD99 | CLOADV / TXTCLOADV | cassette verify | 7.3 |

PRTCLRBUF (BE29h, fill the LPRINT buffer 7938h with 24 spaces and set its length 796Bh to 0) is
only in [Appendix B](B-iocs-reference.md) (read from code).

## 6.1 The RAM layout

The ROM keeps the areas between the machine-code area and the system work area packed together. Each area is delimited by a pointer. These values were read on `build/user.ram` (MON `USER1FFF`, no files, no program, no variables) by `examples/asm/exf_layout.asm`:

| Pointer | Meaning | user.ram |
|---|---|---|
| (7FFEh) | first byte after the USER area = start of the file area | 2000h |
| (7FFEh)+19h | first TXT/BAS file header (the file area starts with a 19h-byte volume header) | 2019h |
| (77B9h) | end of the TXT/BAS files = first DAT file header | 2019h |
| (7973h) | TEXT area start marker (FFh); also ends the DAT files | 2019h |
| (7975h) | TEXT area end marker (FFh) | 201Ah |
| (79E1h) | BASIC program start marker (FFh); the first line is at (79E1h)+1 | 201Bh |
| (79E3h) | BASIC program end marker (FFh) | 201Ch |
| (79FCh) | lowest byte of the named variables, which grow downward from 76FFh | 7700h (none) |

```
0000 +------------------------------+
     | vectors, system bytes        |
0100 +------------------------------+
     | USER (machine-code) area     |  0100 .. (7FFEh)-1
     +------------------------------+ <- (7FFEh)
     | volume header (19h bytes)    |
     | TXT/BAS files (type FBh)     |
     +------------------------------+ <- (77B9h)
     | DAT files (type FCh)         |
     +------------------------------+ <- (7973h)  FFh
     | TEXT area (editor lines)     |
     +------------------------------+ <- (7975h)  FFh
     +------------------------------+ <- (79E1h)  FFh
     | BASIC program lines          |
     +------------------------------+ <- (79E3h)  FFh
     | free memory                  |  (79FCh)-(79E3h)-1 bytes
     +------------------------------+ <- (79FCh)
     | named variables (grow down)  |
76FF +------------------------------+
7700 | system work area             |  7900h bank shadow, 7C00h input buffer,
     |                              |  7D00h tokens, 7E00h string/name buffer,
     |                              |  7F10h math registers, stack below 7FFEh
7FFF +------------------------------+
```

Notes:
- Free memory is (79FCh) − (79E3h) − 1 (0x56E3 bytes on user.ram).
- Typing `AZ=1` at the RUN prompt moved (79FCh) from 7700h to 76F1h: variables take memory from the top of the free space, the program and files from the bottom.
- 7E00h and the bytes after it are overwritten by the file routines (they copy the name to 7E00h–7E17h; DIRFIRST clears 7E00h–7E90h). Do not keep data there across file calls.

Example: `examples/asm/exf_layout.asm`.

## 6.2 Moving memory

### MEMINS — BD3C

| | |
|---|---|
| Call | direct (far call to 04:C1A8h) |
| Inputs | HL = address of the gap, BC = size |
| Outputs | Cy = 0: gap at HL..HL+BC−1 (old contents, not cleared) |
| Preserved | BC, DE, HL, IX, IY (tested). AF changed |
| RAM | (7FFEh), (7973h), (7975h), (79E1h), (79E3h) and (77B9h): every pointer ≥ HL gets +BC. (77B9h) is skipped while 77ABh bit 0 is set |
| Errors | Cy = 1, 7F34h = 60h (out of memory) if (79E3h)+BC ≥ (79FCh); 7F34h = 00h if HL > (79E3h) or the sum overflows |
| Notes | Moves everything from HL up to (79E3h). **Closes files #2 and #3 first** (an output file closed this way is truncated at its current position). Variables do not move |
| Example | examples/asm/exf_memins.asm |

### MEMDEL — BDC9

| | |
|---|---|
| Call | direct (far call to 04:C233h) |
| Inputs | HL = address, BC = number of bytes to remove |
| Outputs | Cy = 0 on success |
| Preserved | BC, DE, HL, IX, IY (tested) |
| RAM | the same pointers as MEMINS, −BC for every pointer ≥ HL |
| Errors | Cy = 1, 7F34h = 00h if HL > (79E3h), or HL + BC overflows or reaches (79FCh). It does **not** check that HL + BC − 1 ≤ (79E3h): a range past the program end makes the move go wrong (read from code) |
| Notes | Closes files #2/#3 first |
| Example | examples/asm/exf_memins.asm, examples/asm/exf_user.asm |

### Growing and shrinking the USER area

The monitor command `USERxxxx` (bank 03:EF61h → EFDCh) works like this:
1. It parses xxxx and checks it: xxxx below 0100h is refused (except 00FFh, which means "no USER area"), and the new end must fit in free memory.
2. With HL = xxxx+1 and DE = (7FFEh): if HL ≥ DE it calls **MEMINS** at DE with BC = HL−DE; otherwise **MEMDEL** at HL with BC = DE−HL.

So the USER area ends where the file area starts, and moving that boundary is one MEMINS or MEMDEL at (7FFEh). Custom code can do the same (tested in `exf_user.asm`: 0100–1FFF → 0100–2FFF and back, a DAT file moves with the file area and still opens):

```asm
        ld      hl, (7FFEh)     ; grow by 4 KB
        ld      bc, 1000h
        call    MEMINS          ; (7FFEh) becomes 3000h
        ...
        ld      hl, 2000h       ; shrink back: delete the last 4 KB
        ld      bc, 1000h
        call    MEMDEL
```

Pitfalls:
- The new part of the USER area holds old bytes (the start of the file area); clear it if needed.
- Never delete the part your own code runs in.
- Do not do this from a program started with `CALL` from a running BASIC program: the BASIC program moves, but the interpreter's own pointers (current line, execution pointer) are not adjusted. From the monitor (`G100`) it is fine. (Read from code, not tested on a running BASIC program.)
- Open files are closed.

### OPENGAP — BF97 and CLOSEGAP — BF9D

| | |
|---|---|
| Call | direct (far calls to 03:C8BAh / 03:C8A7h) |
| Inputs | none |
| Outputs | after OPENGAP the buffer is (7975h)+1 .. (79E1h)−1; (79E3h) = (79FCh)−1 (no free memory left) |
| RAM | OPENGAP = MEMINS at (79E1h) with BC = (79FCh)−(79E3h)−1; CLOSEGAP = MEMDEL of (7975h)+1 .. (79E1h)−1 |
| Errors | as MEMINS / MEMDEL |
| Notes | The editor and the assembler use this pair for a temporary work buffer. Always call CLOSEGAP before returning to BASIC |
| Example | examples/asm/exf_gap.asm (buffer 201Bh..76FDh on user.ram) |

### MEMCHK — BF49

| | |
|---|---|
| Call | direct (far call to 02:E3BEh) |
| Inputs | IY = pointer |
| Outputs | flags of (79E3h) − IY: Cy = 1 if IY is beyond the BASIC end marker, Z = 1 if equal; DE = IY |
| Preserved | HL, IY (tested) |
| Notes | The name is historical: it compares a pointer with the program end, it does not check free memory |
| Example | examples/asm/exf_linehl.asm |

## 6.3 BASIC program lines

A line is stored as follows (discovery notes 5.4; confirmed by typing lines in PROGRAM mode on the emulator):

```
[number high][number low][len][len bytes: tokens ... 0Dh]
```

The program starts with an FFh marker at (79E1h) and ends with an FFh marker at (79E3h). Keywords are `FEh code`. A line number after GOTO is stored as `1Fh hi lo` by the editor. Example: `10 A=5 / 20 PRINT A / 30 GOTO 10` is

```
00 0A 04 41 3D 35 0D   00 14 04 FE 60 41 0D   00 1E 06 FE 2B 1F 00 0A 0D   FF
```

The examples put this program into the snapshot with two `@setup` lines (at 201Ch, and (79E3h) = 2033h).

The line routines share a **line pointer at 7F3Ah**: the address of the line-number high byte of the current line.

### LINEFIND — BF5B

| | |
|---|---|
| Call | direct (far call to 02:EAD2h) |
| Inputs | (7F18h) = line number (16-bit) |
| Outputs | found: Cy = 0, HL = IX = (7F3Ah) = line address, (7F3Ch) = BC = line number |
| Errors | not found: Cy = 1, A = (7F34h) = 40h, and (7F3Ah) = the next higher line or the end marker. This is where a new line with that number belongs |
| Preserved | IY (tested); DE destroyed |
| Example | examples/asm/exf_list.asm, examples/asm/exf_addline.asm |

### LINEFNDHL — BF61

As LINEFIND, but the search starts at HL (address of a line's number high byte) instead of at the program start. Tested in `examples/asm/exf_linehl.asm`: from line 20, searching 30 finds it (Cy = 0, HL = line 30); searching 10 returns Cy = 1, 7F34h = 40h, HL = line 20.

### NEXTLINE — BD7B

| | |
|---|---|
| Call | direct (far call to 01:E5C8h) |
| Inputs | (7F3Ah) = current line |
| Outputs | Cy = 0: (7F3Ah) = HL = next line. Cy = 1: no next line (pointer unchanged) |
| Destroys | DE (tested), AF |
| Example | examples/asm/exf_walk.asm |

### PREVLINE — BC67

| | |
|---|---|
| Call | direct (far call to 02:F30Fh) |
| Inputs | (7F3Ah) |
| Outputs | HL = IX = (7F3Ch) = the **last line that starts at or before (7F3Ah)** |
| Notes | With (7F3Ah) on a line it returns that same line. To get the previous line pass (7F3Ah)−1. On the first line (or with an empty program) no line qualifies: (7F3Ch) is not written and HL = IX = its old contents (tested raw), so check for the first line yourself |
| Example | examples/asm/exf_list.asm |

### LISTLINE — BD6F

| | |
|---|---|
| Call | direct (far call to 01:D860h) |
| Inputs | (7F3Ah) = line |
| Outputs | 7C00h = `number:text` followed by 0Dh; the rest of the buffer up to 7CFFh is filled with 0Dh. HL = 7CFFh |
| Notes | No `:` after the number in TEXT mode. LN2BUF (BBC8h) is a variant that writes "number space text" (read from code) |
| Example | examples/asm/exf_list.asm, examples/asm/exf_addline.asm |

### TOKENIZE — BEE3

| | |
|---|---|
| Call | direct (far call to 01:D8FBh) |
| Inputs | IX = text − 1 (text ends with 0Dh), IY = output − 1 |
| Outputs | Cy = 0: tokens at the output, ending with 0Dh; IY points at that 0Dh, IX at the 0Dh of the text |
| Errors | Cy = 1 (error 55h path: output too long) |
| Notes | The output must stay inside one 256-byte page (only the low byte is incremented). Keywords become `FEh xx`; the space after a keyword is dropped. A line number after GOTO/GOSUB becomes `1Fh hi lo` when it is followed by `:` or the end of the line (tested: `GOTO 10` → `FE 2B 1F 00 0A 0D`); followed by anything else it stays ASCII, as in `PRINT "HI";A:GOTO 10 'X` → `FE 60 22 48 49 22 3B 41 3A FE 2B 31 30 27 58 0D` |
| Example | examples/asm/exf_addline.asm |

### TOKTXT — BEE9

| | |
|---|---|
| Call | direct (far call to 01:CFE1h) |
| Inputs | B = token code (the byte after FEh) |
| Outputs | DE = keyword text, B = length; Z = 1 (DE = 0) if the code is unused |
| Notes | **DE points into ROM bank 01h** (table at 01:D03Bh). When the call returns, the caller's bank is mapped again, so map bank 01h (SETBANK + 7900h, as in `ex_bankread.asm`) to read the text. It happens to work without that when the caller already runs with bank 01h mapped (as BASIC does) |
| Example | examples/asm/exf_toktxt.asm |

### DELLINES — BB3E

| | |
|---|---|
| Call | direct (far call to 01:E452h) |
| Inputs | (7F0Ah) = address of the first line to delete; HL = address of the **length byte** of the last line to delete |
| Outputs | lines removed, (79E3h) = new end with an FFh marker |
| Side effects | then calls CLRRUNFL (BE26h) and IORESET (BD51h), which closes files #2/#3 |
| Notes | Memory freed at the end of the program becomes free memory directly (nothing else lies between (79E3h) and the variables) |
| Example | examples/asm/exf_dellines.asm |

### Adding a line

There is no single IOCS entry that stores a line. `examples/asm/exf_addline.asm` does it with the routines above:
1. TOKENIZE the statement text.
2. LINEFIND the new number. Cy = 1 leaves (7F3Ah) where the line must go.
3. MEMINS 3 + token-length bytes there and write `number high, number low, length, tokens`.

If the line already exists, delete it first (DELLINES) or replace it in place. GOTO targets are converted to `1Fh hi lo` by TOKENIZE when `:` or the end of the line follows them (see TOKENIZE above).

### The TEXT area

The TEXT editor keeps its lines between the FFh markers at (7973h) and (7975h), in the same layout as a program line, but with ASCII text instead of tokens (tested, `exh_bas2txt.asm`):

```
[number high][number low][len][len bytes: ASCII text ... 0Dh]
```

`len` counts the 0Dh. `10 A=5 / 20 PRINT A / 30 GOTO 10` in the TEXT area is

```
FF  00 0A 04 41 3D 35 0D  00 14 08 50 52 49 4E 54 20 41 0D  00 1E 08 47 4F 54 4F 20 31 30 0D  FF
```

The TEXT-mode menu command BASIC converts between the two areas with the next two routines. Both reset the editor state block of the target (17 bytes at 7752h for BASIC, 7763h for TEXT, through 13:C1B3h; read from code).

### BAS2TXT — BDA5

| | |
|---|---|
| Call | direct (far call to 01:DE54h) |
| Inputs | none: the BASIC program |
| Outputs | Cy = 0, A = 0, Z = 1. The TEXT area holds every program line, detokenised (`1Fh hi lo` line references become ASCII). The BASIC program is kept |
| Destroys | AF, BC, DE, HL, IX, IY; 7D00h |
| RAM | the old TEXT area is **replaced**. Works inside OPENGAP / CLOSEGAP, so open files are closed |
| Memory short | when the next line does not fit, it asks `BASIC DELETE OK? (Y)` on row 5 (CLRBAS). Y: the lines already copied are deleted from the program to make room, and at the end the whole program is deleted. Other key: stops with the lines copied so far; Cy = 0, Z = 0, A = the key's character. Same logic as TXT2BAS (tested there) |
| Errors | Cy = 1 if not even one line fits (read from code); 7F34h is not set |
| Example | examples/asm/exh_bas2txt.asm |

### TXT2BAS — BD9F

| | |
|---|---|
| Call | direct (far call to 01:DDB8h) |
| Inputs | none: the TEXT area |
| Outputs | Cy = 0, Z = 1 (A = 0). The program holds every TEXT line, in TEXT order |
| What it does | first empties the program ((79E3h) = (79E1h)+1). Then for each TEXT line: copy the text to 7C00h with TAB (09h) turned into a space, TOKENIZE it into 7D00h, append number + length + tokens at (79E3h). `GOTO 10` becomes `FE 2B 1F 00 0A`. Lines are not sorted or checked for duplicates (read from code) |
| Destroys | AF, BC, DE, HL, IX, IY; 7C00h, 7D00h |
| RAM | the TEXT area is kept, unless memory runs short and the user agrees to delete it |
| Memory short | asks `TEXT DELETE OK? (Y)` on row 5 (CLRTXT). Y: clears row 5, deletes the TEXT lines already converted, continues, does not ask again, and deletes the rest of the TEXT area at the end (Cy = 0, Z = 1). Other key: stops with the lines converted so far; Cy = 0, Z = 0, A = the key's character, TEXT untouched |
| Errors | Cy = 1 if the first line does not fit. **7F34h is not set, and the old program is already gone** |
| Example | examples/asm/exh_txt2bas.asm, examples/asm/exh_txtfull.asm (both answers, with (79FCh) lowered to leave 11 bytes free) |

### CLRBAS — BCF1 and CLRTXT — BCF7

| | |
|---|---|
| Call | direct (far calls to 03:D309h / 03:D2F3h) |
| Inputs | A = screen row 0–5 |
| What it does | clears the row, prints `BASIC DELETE OK? (Y)` / `TEXT DELETE OK? (Y)` at column 0 and waits for a key (WAITK + KEY2AS2 via 03:C456h). The question stays on the screen. **Nothing is deleted**: the caller does that |
| Outputs | A = the key's character. Y: Cy = 1, Z = 1. Any other key: Cy = 0, Z = 0 (BREAK gives A = 05h, RETURN 0Dh) |
| Preserved | IX, IY (tested); AF, BC, DE, HL destroyed (HL = C456h) |
| Pitfalls | The BASIC and TEXT mode keys are acted on as in the ROM menus and **leave your program** for that mode (tested: the call never returned). With 7903h bit 1 set they are ignored instead (read from code). The prompts are used by BAS2TXT and TXT2BAS (row 5) |
| Example | examples/asm/exh_delok.asm |

## 6.4 RAM-disk files

### Format

The file area starts at (7FFEh) with a 19h-byte volume header (on user.ram: `10 12 00 00 01 10 "PC" + spaces ...`; its word at +12h = 0019h is the offset of the first file). Then:
- **TXT/BAS files**, type FBh, up to (77B9h);
- **DAT files**, type FCh, up to the FFh marker at (7973h).

Each file has a 34-byte (22h) header (tested in `exf_fwrite.asm`, `exf_fread.asm`, `exf_fsave.asm`):

| Offset | Size | Contents |
|---|---|---|
| +00h | 1 | type: FBh TXT/BAS, FCh DAT |
| +01h | 8 | name, space padded |
| +09h | 3 | extension, space padded |
| +0Ch | 5 | 0 |
| +11h | 2 | header + data size = distance to the next header |
| +13h | 3 | 0 |
| +16h | 2 | DAT: bytes used, including the 1Ah end mark |
| +18h | 1 | 0 |
| +19h | 1 | DAT: open mode while open (1 input, 2 output, 3 append), else 0 |
| +1Ah | 8 | 0 |
| +22h | | data |

- A DAT file has a fixed **capacity** N (set by FINIT): it holds up to N−1 data bytes plus the 1Ah end mark.
- A BAS file body is `FF 00 03 01` followed by the program lines, without the FFh end marker.
- TXT files hold editor lines (format of 6.3, ASCII) (read from code, not tested).

The two lists are walked separately. Bit 0 of **77ABh** selects which one the name-search routines use: 0 = TXT/BAS list, 1 = DAT list. FINIT and FOPEN set and clear it themselves; FILEKILL, FILEALLDEL and DIRFIRST do not, so set it yourself for DAT files.

**File control blocks** (20 bytes; #2 at **77BBh**, #3 at **77D0h**; tested in exf_fread):

| Offset | Contents |
|---|---|
| +00h | name (11 bytes) |
| +0Bh | mode 1/2/3 |
| +0Ch | header address |
| +0Fh | address of the last data byte (header + capacity + 21h) |
| +12h | current position |

78E5h bit 6 = #2 open, bit 7 = #3 open.

**Names.** FINIT, FILESAVE and FILEKILL parse a BASIC-style name at IX+1: `"NAME.EXT"` followed by 0Dh (leading spaces skipped; the closing quote may be left out). Without an extension FINIT and FILESAVE use `.BAS`. FOPEN instead takes HL = the 11-byte directory form (`"DATA    DAT"`).

**Error codes.** FINIT, FOPEN, FCLOSE, FEOF, FLOF, FILEKILL return BASIC error codes (also in 7F34h; Appendix A). FGETC, FPUTC and FPEEKC return small driver codes in A; SIOERR (BB53h) converts them:

| Driver code | Meaning | BASIC code |
|---|---|---|
| 07h | read past the end of a full file | 87 |
| 0Ah | file not open | 85 |
| 0Bh | wrong mode (e.g. FGETC on an output file) | 12 |
| 0Ch | file full | 77 |
| 0Dh | file number not 2 or 3 | 22 |

Codes 0Ah–0Dh are tested in `examples/asm/exf_ferrors.asm`; 07h is read from code. The conversion by SIOERR was tested for every code with a raw `rt850` run.

### FINIT — BC07

| | |
|---|---|
| Call | direct (far call to 04:F1C4h) |
| Inputs | IX = name − 1 (BASIC form), BC = capacity 1..7FFFh |
| Outputs | Cy = 0: new FCh file at the end of the DAT list, used = 1, data = 1Ah |
| Errors | Cy = 1, A = (7F34h): 60h out of memory, 10h bad name syntax, 95h illegal name (read from code for the last two) |
| Question | If the file exists it shows `FILE INITIALIZE OK? (Y)` on row 4 and waits for a key: Y resizes the file to BC and empties it; any other key returns Cy = 0 and changes nothing |
| Notes | Uses MEMINS, so **open files are closed**. After success 7F34h may still hold 94h from the internal search; trust Cy, not 7F34h |
| Example | examples/asm/exf_fwrite.asm, examples/asm/exf_finitq.asm (answers with `@keys 07`) |

### FOPEN — BC13

| | |
|---|---|
| Call | direct (far call to 04:F2ECh) |
| Inputs | HL = 11-byte name, B = file number 2 or 3, C = mode: 1 input, 2 output, 3 append |
| Outputs | Cy = 0: FCB filled, 78E5h bit set, header +19h = mode. Output starts at the first data byte; append starts on the 1Ah mark |
| Errors | Cy = 1, A = (7F34h): 94h file not found (or not a DAT file), 86h number already in use or file already open, 22h bad number or mode |
| Preserved | IX, IY (tested); AF, BC, DE, HL destroyed |
| Notes | Only existing DAT files can be opened; create them with FINIT |
| Example | examples/asm/exf_fwrite.asm, examples/asm/exf_fread.asm, examples/asm/exf_fround.asm |

### FPUTC — BC1F

| | |
|---|---|
| Inputs | A = byte, B = file number |
| Outputs | Cy = 0 |
| Errors | Cy = 1, A = driver code (0Ch when full) |
| Preserved | IX, IY; BC, DE, HL destroyed (tested) |
| Example | examples/asm/exf_fwrite.asm |

### FGETC — BC19 and FPEEKC — BB5F

| | |
|---|---|
| Inputs | B = file number (input mode) |
| Outputs | A = next byte. At the end A = 1Ah and the position does not move. FPEEKC returns the same byte without advancing |
| Errors | Cy = 1, A = driver code |
| Preserved | IX, IY; BC, DE, HL destroyed (tested) |
| Example | examples/asm/exf_fread.asm, examples/asm/exf_fround.asm; FPEEKC: examples/asm/exf_fpeek.asm |

### FCLOSE — BC25

| | |
|---|---|
| Inputs | B = file number |
| Outputs | Cy = 0. Output/append: writes 1Ah at the position and stores the used size (with the 1Ah) at header +16h. Clears header +19h, the FCB and the 78E5h bit |
| Errors | 22h bad number. Closing a file that is not open is not an error |
| Example | all file examples |

### FEOF — BC2B

| | |
|---|---|
| Inputs | B = file number (input mode) |
| Outputs | A = FFh at the end (next byte is 1Ah or the file is full), else A = 0 |
| Errors | Cy = 1, A = 85h not open, 12h not an input file |
| Example | examples/asm/exf_fread.asm |

### FLOF — BC31

| | |
|---|---|
| Inputs | B = file number |
| Outputs | HL = free bytes: input = capacity − used (4 for "HELLO WORLD" in a 16-byte file); output = room left (8 on a fresh 8-byte file, 1 when it is full) |
| Notes | This is not the BASIC `LOF` "length" one might expect; it is the room left. Tested |

### FILESAVE — BDCF

| | |
|---|---|
| Call | direct (far call to 04:C28Bh) |
| Inputs | IX = name − 1 (BASIC form, default extension .BAS). In TEXT mode HL = name and the TEXT area is saved as .TXT |
| Outputs | Cy = 0: FBh file inserted at (77B9h) (end of the TXT/BAS list); (77B9h) moves up |
| Notes | Outside TEXT mode an existing file is **replaced without a question** (TEXT mode asks `FILE OVERWRITE OK? (Y)`). An empty program is not saved (Cy = 0, nothing written). Closes open files. Tested |
| Example | examples/asm/exf_fsave.asm, examples/asm/exf_dir.asm |

FSAVETXT (BC0Dh, 04:F6ECh) does not create a file: it writes the TEXT area, as lines without numbers, into an **existing** DAT file made with FINIT (chapter 7.2, tested in `exs_fsavetxt.asm`).

### FILEKILL — BDBD

| | |
|---|---|
| Call | direct (far call to 04:C4CBh) |
| Inputs | IX = name − 1 (BASIC form, `*` wildcards allowed); 77ABh bit 0 selects the DAT list |
| Outputs | Cy = 0: file removed (MEMDEL), I/O streams reset (IORESET) |
| Errors | Cy = 1, A = (7F34h) = 94h not found |
| Preserved | BC, DE, HL |
| Notes | In TEXT mode the name is at HL and it asks `FILE DELETE OK? (Y)` |
| Example | examples/asm/exf_fkill.asm |

### FILEALLDEL — BDC3

Deletes every file of the list selected by 77ABh bit 0, from the first header to the end of that list, with one MEMDEL. Tested raw: with bit 0 set, two DAT files were removed and a BAS file kept. The TEXT-mode file menu calls it after `ARE YOU SURE? (Y)` (RFINITQ BD69h, chapter 7.2, `exs_rfinitq.asm`).

### DIRFIRST — BDD5, DIRNEXT — BDB7, DIRPREV — BDB1

File-menu helpers (bank 04). They fill a display buffer at 7E00h (91h bytes) with up to six `NAME    .EXT` entries plus sizes, and keep the selection in 790Eh/790Fh/7911h. The result depends on that menu state: outside TEXT mode, bit 0 of 7911h makes DIRFIRST start at the *last* file (the FILES `B` option), and a stale odd header address there sets it by accident; that is why an early test showed only the last file. Full return conventions are in chapter 7 (tested). To list files, walk the headers instead (`examples/asm/exf_dir.asm`):

```asm
        ld      hl, (7FFEh)
        ld      bc, 19h
        add     hl, bc          ; first header
next:   ld      a, (hl)         ; FBh or FCh: a file; anything else: end
        ...
        ld      bc, 11h         ; header + 11h = distance to the next header
```

### ISFNCHR — BD60

| | |
|---|---|
| Call | direct (far call to 04:C008h) |
| Inputs | A = character |
| Outputs | Cy = 0: allowed in a file name; Cy = 1: not allowed |
| Preserved | A, BC, DE, HL, IX, IY (tested); only the flags change |
| Allowed | `0`–`9`, `A`–`Z`, `a`–`z`, `#` `$` `%` `&` `'` `(` `)` `-` `@` `^` `_` `{` `}` and the kana codes A1h–DFh. Everything else is refused, including space, `!` `"` `*` `+` `,` `.` `/` `:` `;` `<` `=` `>` `?` `[` `\` `]` `` ` `` `|` `~` (all 256 codes tested) |
| Notes | The bank-04 name parser (04:C441h) uses it per character and handles `*` (wildcard) separately; bank 01 calls it too (01:EBF1h and others). Lower case passes this test |
| Example | examples/asm/exh_fnchr.asm |

### The selected file: 790Eh and 7911h

The file menus keep the selection in **790Eh** = number of the file in the current list (1 = first; 0 = none) and **7911h** = its header address. 77ABh bit 0 selects the list (0 TXT/BAS, 1 DAT). The two loaders below take the number from 790Eh, find the file (04:C0E6h), store its header address in 7911h and its name as `NAME    .EXT` at 7E00h. Custom code can simply write 790Eh before the call.

**Pitfall (both loaders, tested):** a number past the end of the list is not reported. The search sets 7F34h = 94h, but the loaders ignore its carry and use whatever (7911h) holds. Count the files yourself (see `exf_dir.asm`) before you set 790Eh.

### FILELOADS — BDDB

| | |
|---|---|
| Call | direct (far call to 04:C562h) |
| Inputs | (790Eh) = file number in the TXT/BAS list (77ABh bit 0 = 0) |
| Outputs | Cy = 0: the BASIC program is **replaced** by the file body (a BAS file's `FF 00 03 01` prefix is skipped; the area is resized with MEMINS/MEMDEL). Then IORESET and CLRRUNFL (open files closed, run state reset). The file stays. A = (7F34h), which is not cleared (it may still hold 94h from an earlier file call) |
| Preserved | BC, DE, HL, IX, IY (tested) |
| Errors | Cy = 1, A = 7F34h: 96h when a TXT file is loaded while 7902h bit 3 (TEXT mode) is clear, or a BAS file while it is set (tested: TXT → 96h); 60h no memory (read from code) |
| Notes | With 7902h bit 3 set (TEXT mode) it loads a TXT file into the TEXT area instead (read from code) |
| ROM bug | **(790Eh) = 0 crashes**: the routine has pushed BC, DE, HL and jumps to the error exit without popping them, so it "returns" to the address in HL (tested). Always set 790Eh ≥ 1 |
| Example | examples/asm/exh_fileload.asm (save PROG.BAS, empty the program, load it back) |

### FLOADTXT — BC01

| | |
|---|---|
| Call | direct (far call to 04:F7D1h) |
| Inputs | (790Eh) = file number in the **DAT** list (the routine sets 77ABh bit 0 itself, and clears it again before returning) |
| Outputs | Cy = 0: the TEXT area is **replaced** by the file's text. Lines end with 0Dh, 0Ah or 0D 0Ah; empty lines are skipped; reading stops at 1Ah or at the used size. The lines are numbered 10, 20, … (start 0 + step, step = word at **78E3h**, 10 after a cold start). The file stays |
| Destroys | AF, BC, DE, HL. IX, IY kept (tested) |
| RAM | 7C00h (line buffer), 7E00h (name), 7911h, 77B5h/77B7h/7778h/777Ah (work). Works inside OPENGAP / CLOSEGAP, so open files are closed |
| Errors | Cy = 1, A = 7F34h: 00h if (790Eh) = 0 (tested); 86h if the file is open (tested); 60h if less than 11h bytes are free or the TEXT area fills up (partial load); 55h for a line of 255 characters or more; 41h if the line number passes 65535 (read from code) |
| Notes | This is the TEXT-mode import of a sequential data file (e.g. one written by `PRINT #` or received over the serial port) |
| Example | examples/asm/exh_floadtxt.asm |

## 6.5 Printer

The 11-pin port has two printer paths. Both bit-bang port 18h and watch IB2 (port 1Fh bit 1).

### PRTOPEN — BEB3, PRTINIT — BEAD

| | |
|---|---|
| Call | direct (far calls to 01:E658h / 01:E671h) |
| Outputs | Cy = 0: printer answered, 79BDh bit 2 set. Cy = 1: no printer (79BDh bit 2, 7902h bit 1 and 7904h bit 0 cleared, 7F34h = 0) |
| Notes | PRTOPEN first checks that no 11-pin I/O is open (78E5h bits 0, 1, 4, 5) and port 60h = 0 (legacy mode), then falls into PRTINIT. PRTINIT sends device-select bytes LSB first and waits for acknowledges on IB2. Tested: no printer → Cy = 1 |
| Example | examples/asm/exf_printer.asm |

### PRTLINE — BDE1

| | |
|---|---|
| Inputs | 7F10h = 24 characters |
| Outputs | Cy = 0 printed, followed by the line-end codes |
| Errors | no printer: Cy = 1, A = (7F34h) = 84h (printer error). Tested |
| Notes | Characters are translated for the printer (01:E6FFh); PRTFLUSH (BE05h) and LPRLINE (BD75h) are built on it |

### PRTBYTE — BCB2, LPTSTR — BF25, LPTCRLF — BF1F

| | |
|---|---|
| Inputs | PRTBYTE: A = byte. LPTSTR: HL = data, B = count (B = 0 sends one 00h). LPTCRLF: none |
| Outputs | Cy = 0 |
| Protocol | per byte: 8 bits MSB first on port 18h bit 1, each clocked by bit 7; then wait while IB2 is high, a pause, a strobe on bit 0. 27 writes to port 18h and about 232,000 T-states (29 ms) per byte (tested) |
| Notes | BASIC's LPRINT uses this path when 78E5h bit 0 is set. With nothing connected IB2 is low, so the routines return Cy = 0: they do **not** detect a missing printer. Read from code: the 87h timeout exit is unreachable (`DEC D / JR NC` never sees a carry), so a printer that stays busy blocks until BREAK, and BREAK returns Cy = 0, NZ, A = 80h |
| Example | examples/asm/exf_printer.asm |

### LPRWAIT — BD81

Waits while IB2 is high, checking BREAK (BFB5h). Returns Cy = 0 when the printer is ready (immediately on the emulator), Cy = 1 on BREAK (read from code).

HDCOPY (BBA4h, 0F:C061h) prints the screen image; it only does so when IN 1Fh = 05h (printer ready), otherwise it returns at once with Cy = 0, A = 2 (tested, chapter 7).

## 6.6 Legacy 11-pin serial port

The legacy serial port is bit-banged: TXD is port 18h bit 7, bit 1 is held high while sending, RXD is port 1Fh bit 2, IB2 (port 1Fh bit 1) gates sending. Settings:

| Byte | Meaning |
|---|---|
| 78EDh | baud, one-hot: 01h 300, 02h 600, 04h 1200, 08h 2400, 10h 4800, 20h 9600 |
| 78EEh | bit 7 = 8 data bits (else 7), bit 6 = parity on, bit 5 = parity type, bit 4 = 2 stop bits, bits 0–2 = line end (1xx CR, 001 LF, otherwise CR LF) |
| 78EFh | end-of-file character (default 1Ah) |
| 78ECh | receive state flags; 78E7h = receive-buffer pointer, buffer at 7B00h |

| Address | Name | What it does | Status |
|---|---|---|---|
| BCE8 | OPENSR | `OUT (18h),0`, delay, `OUT (18h),2`, delay, port 15h: bit 0 cleared, bit 7 set | tested (ports 15h, 18h) |
| BCEB | CLOSSR | port 15h AND 7Eh, `OUT (18h),0` | tested |
| BFAF | WRASR | send A. First waits until IB2 or BREAK. BREAK: Cy = 1, A = 0, 7F35h bit 5 set | BREAK path tested |
| BFB2 | WSTSR | send the 0-terminated string at HL with WRASR | BREAK path tested |
| BD18 | SRBINIT | 7B00h = 0, 78ECh = 0, (78E7h) = 7B00h | tested |
| BFAC | RDASR | next byte from the receive buffer, refilling it from the line (RDBSR1) | BREAK path tested (Cy = 1, A = 0) |
| BCDF | RDBSR0 | receive with a short, baud-dependent wait: no start bit → Cy = 1, A = FFh | tested |
| BCE2 / BCE5 | RDBSR1 / RDBSR2 | receive, waiting for the start bit without a time limit (RDBSR1 first sets port 18h = 3) | read from code |
| BD15 | LRDSR | read a line into (HL) up to the line end / EOF | read from code |
| BCEE | ADCRLF | store the 78EEh line end at (HL), HL advanced | tested (82h → 0D 0A) |

With nothing connected WRASR, WSTSR, HEXSEND and the RDBSR1/2 readers wait forever; only BREAK ends them.

Example: `examples/asm/exf_sio11.asm` (holds BREAK down with `@setup brk 1`).

**How the ROM samples the line** (00:9110h, the receiver of TEXT > Sio > Load; read from code and run in rt850). It sets port 18h = 3 (bit 0 tells the other side to send, bit 1 is held), then polls port 1Fh for the start bit (bit 2 high) or BREAK (bit 7). It reads the start bit again half a bit later, then once more into a bit that is shifted out, then the data bits (8, or 7 when 78EEh bit 7 is clear), then the parity bit when 78EEh bit 6 is set. It does not read the stop bit. A data bit is 0 when port 1Fh bit 2 is high. Sending (00:90F2h), it raises port 18h bit 1 and waits for port 1Fh bit 1 (the other side ready) or BREAK, then writes each bit to port 18h bit 7, inverted. TEXT > Sio Load and Save use this port, not the USART of 6.7 (port 60h = 0); MON R and W are in 6.8.

rt850 emulates this port at the same level ([rt850's commands](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/tools/rt850/README.md) `sioin`, `sio` and `sioout`), as g800 does: one bit for each read of port 1Fh, or each write of port 18h, so the ROM's delay loops do not matter. That is how the TEXT > Sio steps in [1.4](01-running-programs.md#14-basic-programs-over-the-cable) were run.

## 6.7 G850V USART

The G850V/VS has a real USART on ports 70h–74h; port 60h selects the 11-pin mode (0 legacy, 1 PIO, 2 UART).

### SIOOPEN — BBF5

| | |
|---|---|
| Call | direct (far call to 0E:CD94h) |
| Inputs | 78EDh baud, 78EEh format, 77E5h flow control |
| Outputs | Cy = 0. Interrupts enabled |
| Ports | 0038h = `JP BC37h` (receive interrupt), 63h = 0, 60h = 2, 74h = 1, 73h reset pulse, 70h = 08h + n (n = 0 for 300 … 5 for 9600 bps; tested for every rate), 71h = mode 4Eh (+10h parity on, +20h even), then 10h and 05h; 63h = 14h at the end |
| Notes | Does not set 78E5h bit 5 (BASIC's OPEN does that) |
| Example | examples/asm/exf_uart.asm |

### SIOPUT — BBE9, SIOGET — BBEF, SIOPEEK — BB59, SIOPEEKW — BB65

| | |
|---|---|
| Inputs | SIOPUT: A = byte |
| Outputs | SIOGET: A = byte; SIOPEEK: A = next byte, NZ if one is there (not consumed) |
| Errors | Cy = 1 and A = 00h BREAK (7F35h bit 5 set), 03h timeout, 0Eh USART not ready, 0Fh port 1Dh bit 0 set (battery) |
| Notes | The timeout is (779Eh) ticks of the 1 s timer (default 02D0h). With hardware flow control (77E5h bit 1) SIOPUT waits for CTS (port 63h bit 3). Received bytes go to a ring buffer at 7B00h (77A2h/77A3h). Tested: SIOPUT timeout (03h) and BREAK (00h). SIOGET/SIOPEEK read from code |

### SIOCLOSE — BBFB

Sends the EOF character (78EFh) and, with flow control, XOFF; waits for the transmitter; then shuts the USART down (60h = 0, 74h = 0). Tested: with no USART the send fails after 65536 polls with Cy = 1, A = 0Eh.

### SIOERR — BB53

| | |
|---|---|
| Inputs | A = driver code |
| Outputs | A ≠ 0: Cy = 1, (7F34h) = BASIC code from the table 01:EA97h: 01→80, 02→82, 03→81, 04→60, 05→41, 06→41, 07→87, 08→95, 09→96, 0A→85, 0B→12, 0C→77, 0D→22, 0E→72, 0F→99 |
| Notes | A = 0 (BREAK) sets 7F35h bit 5 and returns **Cy = 0**. Tested for every code (raw `rt850` run; `exf_uart.asm` checks 0Eh → 72) |

### SIOINIT — BFC4

Despite the name, this is the system-defaults routine of the cold start (tested in `exf_sioinit.asm`):
- 78EDh = 04h, 78EEh = 82h, 78EFh = 1Ah, 779Eh = 02D0h, 77E5h = 02h;
- RAM hooks 78F7h/78FAh/78FDh = RET, 0038h = `JP BC37h`;
- 78F0h, 7965h, 7798h = 0 (also 792Fh and 777Bh, read from code), and other bytes in 78F1h–78F5h and 78E3h (the HWINIT part, chapter 7.1);
- port 17h = 07h (interrupt mask), port 70h = 02h.

To change only the serial settings, write 78EDh–78EFh yourself.

## 6.8 Intel HEX transfer

### HEXSEND — BE0B

| | |
|---|---|
| Call | direct (far call to 0E:CEA7h) |
| Inputs | DE = first address, HL = last address (inclusive), BC = offset added to the addresses written in the records |
| Outputs | Cy = 0 when done; Cy = 1, A = 0 on BREAK |
| Notes | Builds each record (16 data bytes at most) at 7B00h, adds the 78EEh line end and sends it with WSTSR (legacy serial port). Ends with `:00000001FF` and the EOF character (read from code) |
| Example | examples/asm/exf_hexsend.asm: the bytes 01–06 at 1000h with BC = F100h give `:06010000010203040506E4` CR LF at 7B00h (address 1000h + F100h = 0100h); the send then waits for IB2 until BREAK |

### HEXRECV — BE11

Receives Intel HEX through RDASR and stores the data: DE = load address, BC = offset, A bit 0 = use the record addresses; returns HL = highest address written, and tracks lowest/highest at 7C98h/7C9Ah. Read from code: `rt850` has no serial port, so HEXRECV was not called directly. The monitor's `R` command, which receives Intel HEX the same way, was run end to end on the g800 emulator with its serial input fed from a file: `build/ex_hello.hex` loaded at 0100h–0121h and the monitor showed `INFO:0100-0121` ([The kit's tools](tools.md#g800-the-emulator-with-a-window)).

## 6.9 Cassette

CSAVE (BD27h, BASIC program), CLOAD (BD1Bh), TXTCSAVE (BD8Dh, named BSAVE before) and TXTCLOAD (BD93h, named BLOAD before) use the bank-01 tape code: header block at 7C80h (type 02h BASIC, 04h ASCII TEXT lines, 16-byte name, 0Dh, sizes), bits as Xout tones on port 18h bit 7, input on Xin. Despite the old names, BD8D/BD93/BD99 save, load and verify **TEXT-area lines as ASCII**, not machine code. Details and test status in chapter 7.

A raw run of TXTCSAVE (then named BSAVE; DE = 0100h, HL = 0103h, BC = 0-terminated name of at most 8 characters) produced several hundred thousand toggles of port 18h bit 7; a name containing `"` was rejected with 7F34h = 95h. DE and HL are the first and last byte of the TEXT lines (chapter 7.3, read from code). The run time and the tape signal were not checked: rt850 has no cassette device.

## 6.10 Examples

All are tested:

| File | Shows |
|---|---|
| exf_layout.asm | the area pointers and free memory |
| exf_memins.asm | MEMINS / MEMDEL and their pointer fix-ups and error |
| exf_user.asm | growing and shrinking the USER area |
| exf_gap.asm | OPENGAP / CLOSEGAP |
| exf_walk.asm | walking the program with NEXTLINE |
| exf_list.asm | LINEFIND, PREVLINE, LISTLINE |
| exf_toktxt.asm | TOKTXT with bank 01h mapped |
| exf_addline.asm | TOKENIZE + LINEFIND + MEMINS: inserting a line |
| exf_dellines.asm | DELLINES |
| exf_fwrite.asm | FINIT, FOPEN output, FPUTC, FCLOSE, header bytes |
| exf_fread.asm | hand-built file, FOPEN input, FLOF, FEOF, FGETC, FCB |
| exf_fround.asm | write, append, read back |
| exf_ferrors.asm | file error codes |
| exf_finitq.asm | the FINIT question answered with `@keys` |
| exf_fsave.asm | FILESAVE of a BASIC program |
| exf_fkill.asm | FILEKILL of a DAT file |
| exf_dir.asm | listing the directory |
| exh_bas2txt.asm | BAS2TXT: the program copied into the TEXT area |
| exh_txt2bas.asm | TXT2BAS: TEXT lines (with a TAB) tokenised into the program |
| exh_txtfull.asm | TXT2BAS with little memory: both answers to `TEXT DELETE OK? (Y)` |
| exh_delok.asm | CLRBAS / CLRTXT questions answered with `@keys` |
| exh_fnchr.asm | ISFNCHR on all 256 codes |
| exh_fileload.asm | FILELOADS of a saved BAS file |
| exh_floadtxt.asm | FLOADTXT of a DAT file with CR LF / LF lines |
| exf_linehl.asm | LINEFNDHL, MEMCHK |
| exf_fpeek.asm | FPEEKC: look ahead without reading |
| exf_hexsend.asm | HEXSEND: the Intel HEX record, then BREAK |
| exf_printer.asm | both printer paths without a printer |
| exf_sio11.asm | legacy serial open/close, BREAK and timeout returns |
| exf_uart.asm | USART open, timeout, close error, SIOERR |
| exf_sioinit.asm | SIOINIT defaults |
