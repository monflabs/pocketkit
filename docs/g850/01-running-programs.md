# 1. Running a program on the machine

This chapter is about the machine itself: where a machine-code program lives in the PC-G850V(S), how it gets there, and how it starts. It uses `examples/asm/ex_hello.asm`, a 34-byte program that clears the screen, prints `HELLO, G850!` on row 0 and returns.

Building the program, and trying it on an emulator first, is the job of the tools:
- the `pocket` command ([My first project](../cli/first-project.md)): `pocket build`, `pocket test`, `pocket run`, `pocket deploy`;
- or, inside this repository, the kit's Python tools ([The kit's tools](tools.md)).

Both write the same three files for a program, and this chapter uses them:

| File | Contents | Used for |
|---|---|---|
| `NAME.bin` | the raw bytes, for address 0100h | emulators that load a binary (PockEmul) |
| `NAME.hex` | Intel HEX, CR LF line ends, ending with `:00000001FF` | the monitor's `R` command, over a serial cable |
| `NAME.txt` | the bytes in rows of 8, with the checksum the monitor's `D` command shows for each 16-byte block | typing the program in by hand |

## What you need

- A PC-G850V or PC-G850VS. Both run the same machine code.
- The program's files, built as above.
- A serial cable, only to load the program over the 11-pin port ([section 1.2](#12-loading-a-program), method B).

## 1.1 Where a program can live: the USER area and its limits

| Limit | Value | Source |
|---|---|---|
| Address space for programs | RAM 0000h–7FFFh only; 8000h–FFFFh is ROM. The monitor's `R` skips data aimed at 8000h or above | [2.1](02-basics.md#21-memory-map-seen-by-a-program); HEXRECV code 0E:CFFAh |
| The machine-code (USER) area | 0100h up to the end set with the monitor command `USERxxxx`. Without it the file, TEXT and BASIC areas start at 0100h and will overwrite a loaded program | manual 10.2; chapter 6.1 |
| Largest USER area | the new end must fit in free memory, otherwise MEMORY ERROR. `USER00FF` removes the area; the files move down with it | manual 10.2; chapter 6.1 |
| What else is in RAM | 0000h–00FFh: restart vectors and the autostart area (2.1). 7700h–7FFFh: the system work area and the stack. Use neither | [2.1](02-basics.md#21-memory-map-seen-by-a-program) |
| Stack | the ROM's stack, about 7FF6h–7FF8h on entry ([2.2](02-basics.md#22-starting-a-program-what-it-receives)). Keep the program's own use modest and return with SP unchanged | tested |
| What keeps the USER area | NEW leaves it alone (a program line typed, NEW, then `CALL &H100` still runs). Answering Y to "MEMORY CLEAR O.K.?" (after a reset) erases all memory | tested |
| Monitor access | MON is refused when a password is set | manual 10.1 |
| Serial transfer from a PC | needs about 300 bytes of free memory | manual, Appendix A |
| End of a program | `RET`, back to the monitor or to BASIC | manual 10.2 (G) |

`USER01FF` reserves 0100h–01FFh, which is enough for small programs; the build tools print the smallest page-rounded value a program needs. A Forth program compiled by pkforth also needs room for its stacks at the end of the area, which the tools include in that value.

## 1.2 Loading a program

There are three ways to get the bytes into the machine: type them in with the monitor, send them through the 11-pin serial port, or write the source on the machine and use the built-in assembler. Start with:

1. On the machine, in BASIC (RUN or PRO mode), type `MON` and press RETURN. The screen shows `MACHINE LANGUAGE MONITOR` and the `*` prompt.
2. Type `USER01FF` and RETURN. The machine answers `FREE:0100-01FF`.

**A. Typing it in (no cable).** Tested: this whole sequence was typed into a freshly booted ROM on the emulator, and it printed the message.

3. Type `S0100` and RETURN. The monitor shows `0100:xx-` (the old byte).
4. Type the bytes from `ex_hello.txt`, each followed by RETURN: `3E`, `20`, `06`, `90`, … `30`, `21` (34 bytes). The monitor moves to the next address after each one.
5. Press BREAK to get back to the `*` prompt.
6. Optional check: `D0100` shows the first block with checksum `(DA)` under the address. Compare it with the `D0100 checksum DA` line of `ex_hello.txt`; the next block (`D0110`) should show `BA`.

The monitor's `E100` command opens a full-screen hex editor that is quicker for long programs (manual, chapter 10.2).

**B. Through the serial port, with a cable.** Tested on a PC-G850VS with an FTDI FT232R cable (signals inverted, as below) at 1200 baud: `pocket deploy` loaded the 2,518-byte mandel example (`R` reported `INFO:0100-0AD5`) and the 6,363-byte life example (`INFO:0100-19DA`, 17,914 bytes of HEX in 3 min 9 s), and both ran. The machine side was also run in g800 and rt850.

What you need:
- A level-converting cable. The 11-pin port carries **inverted TTL-level** RS-232 signals (0 V = mark, 5 V = space), so a PC's serial port or a plain USB-serial adapter cannot be connected directly. Either:
  - Sharp's CE-T800 / CE-T801 cable (RS-232 levels, null-modem wiring built in) plus a USB-to-RS-232 adapter; or
  - an FTDI FT232R USB-to-TTL cable (5 V) with RXD, TXD, RTS and CTS **inverted** once with FTDI's FT_PROG tool, wired: FTDI GND → pin 3, RXD → pin 7 (TXD), TXD → pin 6 (RXD), CTS → pin 4 (RTS), RTS → pin 9 (CTS), and a 10 kΩ resistor between pins 4 and 3 (manual, Appendix A). Pin 1 is the leftmost when looking at the left side of the machine.
- The machine's serial settings, in TEXT mode → `S` (SIO) → `F` (Format). The defaults are 1200 baud, 8 data bits, 1 stop bit, no parity, end of line CR LF, end of file 1A, flow RS/CS (tested in `exf_sioinit.asm`: SIOINIT writes 78EDh = 04h, 78EEh = 82h, 78EFh = 1Ah, 77E5h = 02h). The computer's side must match.

Steps, after 1 and 2 above:

3. Connect the cable.
4. On the machine, at the `*` prompt, type `R` and RETURN. It waits for data (`R` alone uses the addresses in the records; `R0100` would load at 0100h whatever the records say).
5. On the computer, send `ex_hello.hex`: with `pocket deploy --port PORT`, or with the kit's `tools/sendhex.py` ([The kit's tools](tools.md#sending-over-serial-sendhexpy)). Both send 8 data bits, no parity, 1 stop bit with RTS/CTS flow control, at 1200 baud unless told otherwise.
6. When the end-of-file byte 1Ah arrives after the end record, the machine shows the address range it loaded (`INFO:0100-0121` for this program, seen on g800) and the `*` prompt. A checksum error gives I/O DEVICE ERROR (CLS clears it). To give up, hold BREAK until the prompt comes back.

Two things the sender must do, both found on the PC-G850VS (and then measured in rt850):
- **Send 1Ah at the end.** `R` keeps reading after the end record until the end-of-file character (78EFh, 1Ah by default).
- **Pause after each record.** `R` reads the line bit by bit, with no buffer, and it holds the line ready all along: it never asks the sender to wait. After each record's line end it stores the record, which takes 45,600 T-states (5.7 ms) before it reads the line again. The next byte, sent straight after, arrives during that time; its start bit is missed, the record is misread, and `R` stops with I/O DEVICE ERROR. `pocket deploy` and `sendhex.py` wait 20 ms after each line. TEXT > Sio > Load has no such pause between lines ([1.4](#14-basic-programs-over-the-cable)).

The monitor's `W0100,0121` sends memory back as Intel HEX the same way.

**C. On the machine's assembler.** The built-in assembler (BASIC key with SHIFT: ASMBL) assembles a source written in the TEXT editor into the USER area (manual, chapter 11). Its syntax is not z88dk's (no `include`, `defm`, macros), so the guide's sources cannot be used as they are; only the bytes or a hand translation can.

## 1.3 Starting a program

**From the monitor.** Press CLS, then type `G100` and RETURN. The screen shows `HELLO, G850!` on row 0 and the `*` prompt below it.

Why CLS first: when the program returns, the monitor moves to a new line. If the `*` prompt was on the bottom row, that scrolls the whole screen up and row 0 (the message) disappears; only an empty screen and the prompt remain (seen on g800). CLS puts the prompt back on row 0.

**From BASIC.** `CALL &H100` in RUN mode (or in a program line) runs it too: the message appears on row 0, and BASIC's `>` prompt two rows below (tested). What the program receives in its registers, started either way, is in [2.2](02-basics.md#22-starting-a-program-what-it-receives).

The program stays in the USER area until the area is removed or memory is cleared, so it can be run again at any time.

## 1.4 BASIC programs over the cable

The machine sends and receives BASIC programs as text, in TEXT mode, over the same cable and the same 11-pin port as `R` (B above). The text editor's lines (the TEXT area, [6.3](06-memory-files-io.md#the-text-area)) sit between the serial line and the BASIC program; its BASIC CONVERTER turns them into a program and back. Tested in rt850, whose emulated 11-pin port runs the ROM's own code ([6.6](06-memory-files-io.md#66-legacy-11-pin-serial-port)), and both ways on a PC-G850VS with an FTDI FT232R cable at 1200 baud (`pocket deploy` and `pocket receive`).

| Keys | Screen | Does |
|---|---|---|
| TEXT | `*** TEXT EDITOR ***`: Edit Del Print / Sio File Basic Rfile | the TEXT menu |
| TEXT, S | `<< SIO >>`: Save Load Format | the serial menu |
| TEXT, S, F | baud rate, data bit, stop bit, parity, end of line, end of file, line number, flow | the settings (1.2 B); line number must be yes |
| TEXT, S, L | `--- RECEIVING ---` | receives lines into the TEXT area, **replacing** it without asking, until the end-of-file byte; then the SIO menu again |
| TEXT, S, S | `--- SENDING ---` | sends the TEXT area, then the end-of-file byte |
| TEXT, B | `<< BASIC CONVERTER >>`: Basic←text Text←basic | the converter |
| TEXT, B, B | `--- CONVERTING ---` | **Basic←text** (TXT2BAS): the TEXT area becomes the BASIC program. If a program exists it asks `BASIC DELETE OK? (Y)` first: Y replaces it |
| TEXT, B, T | `--- CONVERTING ---` | **Text←basic** (BAS2TXT): the program becomes the TEXT area. If the TEXT area has lines it asks `TEXT DELETE OK? (Y)` first |

The keys are the letters, not the arrows: B and T run the code at 03:CD8Eh and 03:CDB1h. Each line goes over the cable as its number, then its text, then the end of line. Load keeps everything after the digits as the line's text, including a space; Basic←text keeps that space too, as one more byte in the line. Save writes the number and the text with nothing between them. So `10PRINT A` gives the program that typing `10 PRINT A` gives, and a program converted with Text←basic is sent as `10PRINT A`.

To send a program: TEXT, S, L on the machine, then send the text from the computer (`pocket deploy FILE.bas --port PORT`), then TEXT, B, B. To get one back: TEXT, B, T, then TEXT, S, S while the computer listens (`pocket receive FILE.bas --port PORT`). [The pocket command](../cli/README.md#basic-programs) has the details.

## Next steps

- [Chapter 2](02-basics.md): the memory map, what a program receives on entry, and how to call the ROM (directly and with far calls).
- [Chapter 3](03-display.md) onwards: the routines by topic; [examples/asm/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/asm/README.md) lists the example programs by topic.
- [The kit's tools](tools.md): building, testing on the emulator that runs the real ROM, and the g800 and PockEmul emulators.
