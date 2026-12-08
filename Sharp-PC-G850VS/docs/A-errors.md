# Appendix A. BASIC error codes

ROM routines report errors with **Cy = 1** and the code below, in BCD, in **7F34h** (chapter 2.5). For example, 7F34h = 22h means error 22. ERRDISP (BE08h) prints `ERROR nn` for the current code.

Source: the PC-G850V(S) user's manual, Appendix K (printed pages 289–290, PDF pages 305–306, of the English translation V3.0 in `research/`). The table has the same codes as the manual; the wording is shortened, and the notes below list where it differs. BASIC shows only the number: `ERROR nn`, followed by `IN line` in a program.

`inc/g850.inc` names twenty of the codes, for comparing with 7F34h: `E_SYNTAX` 10h, `E_MODE` 12h, `E_OVERFLOW` 20h, `E_DIV0` 21h, `E_ILLEGAL` 22h, `E_NODIM` 31h, `E_RANGE` 33h, `E_NOLINE` 40h, `E_NOMEM` 60h, `E_IO` 72h, `E_FILEOVF` 77h, `E_TIMEOUT` 81h, `E_PRINTER` 84h, `E_NOTOPEN` 85h, `E_INUSE` 86h, `E_EOF` 87h, `E_TYPE` 90h, `E_NOFILE` 94h, `E_FILENAME` 95h, `E_FILETYPE` 96h.

**Tested on `rt850`:** the codes marked ✓ were produced by typing BASIC into the real ROM: `PRINT 1/0` (21), `PRINT SQR -4` and `PRINT FACT 0.5` (22), `PRINT 9E99*1E9` (20), `X=B(1)` with no DIM (31), `DIM B(3)` twice (30), `DIM B(3)` then `X=B(5)` (32), `PRINT CHR$ 300` (33), `A="X"` (90), `CONT` after a cold boot (13), `GOTO 20` with no line 20 (40), `WEND` or `RETURN` typed in RUN mode (12), and the one-line programs `10 RETURN` (51), `10 READ A` (53) and `10 WEND` (64). The others come from the manual.

| Code | Meaning | Code | Meaning |
|---|---|---|---|
| 10 | syntax error ✓ | 55 | string or line longer than 255 bytes |
| 12 | command not allowed in this mode (RUN/PRO) ✓ | 60 | out of memory |
| 13 | CONT not possible ✓ | 61 | missing ENDIF |
| 14 | no program for PASSWORD | 62 | missing REPEAT |
| 15 | illegal address for BSAVE M | 63 / 64 | missing WEND / missing WHILE (WEND raises 64h, 0E:CB5Ch) ✓ |
| 20 | overflow (≥ 10^100) ✓ | 66 | extra CASE/DEFAULT |
| 21 | division by zero ✓ | 68 | missing ENDSWITCH |
| 22 | illegal operation (√−4, LN 0, FACT 0.5, ASN 2, …) ✓ | 69 | missing SWITCH |
| 30 | array already dimensioned ✓ | 70 | cannot print with the current USING format |
| 31 | array not dimensioned ✓ | 71 | illegal USING format |
| 32 | array index out of range ✓ | 72 | I/O error |
| 33 | value out of range ✓ | 77 | file overflow |
| 40 | line number or label does not exist ✓ | 80 | checksum error |
| 41 | illegal line number | 81 | timeout |
| 43 | RENUM/LCOPY error | 82 | type mismatch in BLOAD |
| 44 | end line < start line | 83 | type mismatch in INPUT# |
| 50 | stack too deep (GOSUB, FOR, REPEAT, WHILE, SWITCH) | 84 | printer error |
| 51 | missing GOTO; also RETURN without GOSUB (00:83B0h) ✓ | 85 | device or file not open |
| 52 | missing NEXT | 86 | device or file number already in use |
| 53 | missing READ: no DATA left to read (02:E8E3h) ✓ | 87 | end of file |
| 54 | buffer overflow | 90 / 91 | type mismatch (90 ✓) |
| |  | 92 | wrong password |
| |  | 93 | password protected |
| |  | 94 | file not found |
| |  | 95 | illegal file name |
| |  | 96 | file type mismatch (BASIC vs TEXT) |
| |  | 97 | more than 255 files |

Underflow is not an error: the result is set to 0.

Differences from the manual:
- **51**: the manual only says "missing GOTO". The ROM also raises 51h for RETURN without GOSUB (00:83B0h).
- **64**: the manual lists 63 and 64 both as "missing WEND". In the ROM, WEND raises 64h when the innermost open block is not a WHILE (0E:C286h → CB5Ch), so 64 means "WEND without WHILE".
- **22**: the examples are not in the manual; they are the cases tested in chapter 5.3.

The serial routines turn their driver's codes into these BASIC codes through SIOERR (BB53h, table at 01:EA97h): 01h → 80, 02h → 82, 03h → 81, 04h → 60, 05h and 06h → 41, 07h → 87, 08h → 95, 09h → 96, 0Ah → 85, 0Bh → 12, 0Ch → 77, 0Dh → 22, 0Eh → 72, 0Fh → 99 (read from code, `research/850VS_DISCOVERY.md`).

The ROM can also report two codes that the manual does not list:
- **56**: PRINT line too long. PRINT builds its output line in the buffer at 7D00h, with the column in 79E7h. Each `,` moves to the next 12-column tab stop, and when that would pass column 255 the formatter (02:F335h → 00:8371h) reports error 56. `PRINT 1,1,…,1` with 20 commas works (the line ends at column FCh); with 21 commas it gives ERROR 56. Semicolons never cause it: the column just wraps past 255. Tested: `examples/asm/exi_err56.asm`. A copy of the same code in bank 13h (13:CFDCh) can raise it too; that path was not tested.
- **99**: SIOERR (BB53h) gives it for serial driver code 0Fh. Its meaning was not established.
