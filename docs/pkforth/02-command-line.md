# 2. Command line

```
pkforth [options] prog.fs [-o out.asm|out.bin|out.com|out.prg|out.z1|out.bas|out.pbf|out.8xp|out.9xz]
pkforth [options] prog.asm -o out.bin
```

With the `pocket` command, these options go in the project's `pocket.json`, as a list: `"pkforth": ["--dstack", "512", "--size"]`. `pocket build` and `pocket test` pass them to pkforth, followed by the source's own `\ pkforth` lines ([chapter 7](07-testing-programs.md#72-directives)). `--target` is always the project's, so it does not go there. `pocket pkforth -- ARGS` runs pkforth itself with those options and ARGS; a `--target` in ARGS replaces the project's, which is how `pocket` compiles for another platform. Calling pkforth without `pocket` is in [appendix A](A-pkforth-on-its-own.md).

Options and the file name can come in any order. With no file, or with an option it does not know, `pkforth` prints its list of options and stops. That list is the table below.

| Option | Meaning |
|---|---|
| `-o FILE` | Output file, by its extension: `.asm` the assembly, `.bin` the program's bytes, `.prg` a Commodore 64 program ([8.j](08j-c64.md)), `.8xp` a TI-84 Plus CE program ([8.d](08d-ti84ce.md)), `.9xz` a TI-92 Plus program ([8.f](08f-ti92p.md)), `.com` a DOS program ([8.l](08l-dos.md)), `.z1` a file for `BLOAD` on the Casio FX-890P, Z-1 and Z-1GR ([8.m](08m-fx890p.md)), `.bas` a BASIC program that installs it on the Casio FX-870P and VX-4, `.pbf` a file for a loader there ([8.o.1](08o-fx870p.md#8o1-loading-and-running-a-program)). pkforth assembles its output itself in every case ([chapter 13](13-the-assembler.md)). The default is the source's name with `.asm` instead of its extension, in the same folder: `pkforth src/prog.fs` writes `src/prog.asm`. |
| `-l FILE` | Also write a listing of the assembly: each line with its address and its bytes. |
| `--name NAME` | The program's name on a calculator (`.8xp`: 1 to 8 capitals or digits; `.9xz`: 1 to 8 lower-case letters or digits). The default is the output file's name. |
| `--entry WORD` | The word to run. The default is `MAIN`; without a `MAIN`, the last colon definition of the program (not of the prelude). The entry word must be a colon definition. |
| `--target NAME` | The platform to compile for: `g850` (the default: the PC-G850V and PC-G850VS), `z80`, `ez80`, `ti84ce`, `m68k`, `ti92p`, `lh5801`, `pc1500`, `6502`, `c64`, `6809`, `8086`, `dos`, `fx890p`, `z1gr`, `hd61700`, `fx870p` or `vx4`, in upper or lower case. `--target help` lists them; [chapter 8](08-platforms.md) has a page for each. |
| `--org ADDR` | Load address. The default is the platform's: 0100h for `g850`, `z80` and `lh5801`, 000100h for `ez80`, 001000h for `m68k`, 40C5h for `pc1500`, 0800h for `6502`, 0801h for `c64`, 0800h for `6809`, 0100h for `8086` and `dos`, 2000h for `fx890p` and `z1gr`, 1000h for `hd61700`, 1CD0h for `fx870p` and `vx4`, D1A87Fh for `ti84ce`, and 0 for `ti92p`, which AMS relocates. |
| `--dstack N` | Bytes reserved for the data stack. The default is 256. Z80 platforms only (`g850`, `z80`): the other processors' stacks have a fixed place, given on their platform's page. |
| `--rstack N` | Bytes for the memory return stack, used only by recursive words and CATCH. The default is 128. Z80 platforms only, as `--dstack`. |
| `--float FORMAT` | The floating-point numbers ([5.12](05-words.md#512-floating-point)): `f32`, the default, IEEE 754 single precision, two cells on the data stack; `f32-stack`, the same on a float stack of their own; `f64`, IEEE 754 double precision, four cells on the data stack; `f64-stack`, the same on a float stack; `bcd`, BASIC's 10-digit decimal numbers on a float stack ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers) and [8.h.8](08h-pc1500.md#8h8-basics-numbers)), with `--target g850` or `pc1500` only. The float words work with each; BASIC's functions (`FSQRT`, `FSIN`…) need `bcd`. |
| `--fstack N` | Floats on the float stack of `--float f32-stack` (two cells each), `f64-stack` (four cells each) or `bcd` (8 bytes each), 1 to 1000. The default is 16. Only a program that uses floats has a float stack. |
| `--no-break` | Leave out the BREAK-key checks ([4.7](04-runtime-model.md#47-break)). `g850`, `c64`, `fx890p`, `z1gr`, `fx870p` and `vx4` have them: on the other platforms this option changes nothing. |
| `--playground` | Add the input words `KEY`, `GETKEY`, `KEY?`, `INKEY`, `KEY-CLEAR` and `ACCEPT` to a plain machine, for a program that runs in pkforth's [playground](https://monflabs.github.io/pocketkit/playground/) or in the machine's simulator with `--keys` ([8.4](08-platforms.md#a-keyboard-for-the-plain-machines)). On the other platforms it is an error. |
| `--size` | Smaller code, slightly slower. On the Z80 platforms (`g850`, `z80`), a `jp` becomes `jr` where its target is certainly in reach (1 byte less, 2 T-states more when taken), the floating-point words `F+` `F-` `F*` `F/` and the conversions are calls to shared routines instead of inline code, and a loop over a table of cells with a variable count is not compiled twice ([10.a](10a-z80.md)). On the other processors, a loop is not compiled twice either, `/` and `MOD` by a power of two call the division routine except where the code in place is short, and the eZ80 and the 68000 take shorter routines for multiplication and division. The effect on the benchmarks is in [8.a-2](08a-2-g850-performance.md). |
| `--comments MODE` | How much Forth source goes into the asm as comments: `none`, `lines` (the default: each source line above its code, and the inlined words marked) or `code` (also the exact Forth words above each piece of code they generate). See [3.4.1](03-how-a-program-is-compiled.md#341-source-comments). |
| `--no-opt` | Turn off the IR optimiser: no inlining, folding or IR peepholes. The back end still uses its virtual stack. |
| `-I DIR` | Add a folder to the `INCLUDE` search path. May be repeated. |
| `--dump-ir` | Print the IR of every compiled word on stderr: after the optimiser, or before it with `--no-opt`. |
| `--run` | Do not generate code. Instead, run the entry word in the compiler's own evaluator and print its output on stdout. Useful for checking a program on the PC, for any platform. Machine words ([8.3](08-platforms.md#83-machine-words)) cannot run there. |
| `--dump ADDR LEN` | With `--run`: afterwards, print LEN bytes of the simulated memory from ADDR, in hex, on one line. Without `--run` it does nothing. |
| `--model MODEL` | 8086 family only: `tiny` (the default), the code, the data and the stacks in one segment of 64 KB, or `small`, the code in a segment and the rest in another ([4.f.2](04f-8086.md#4f2-segments-and-addresses)). `fx890p` and `z1gr` have `tiny` only. |
| `--cpu NAME` | The processor's level, for a family that has several: `--cpu 80186` compiles a program for `8086` or `dos` with the 80186's instructions ([4.f](04f-8086.md)). With `--run`: run with the cells of another processor instead of the target's: `z80`, `ez80`, `m68k`, `lh5801`, `6502`, `8086`, `80186` or `hd61700`, or the test CPUs `eval24` (24 bits) and `eval32` (32 bits, high byte first), which have no back end; pkforth's tests use them to check the compiler for processors to come ([chapter 12](12-testing-the-compiler.md)). Without `--run`, only the target's own processor, or another level of its family that the machine can run, is accepted. |
| `--version` | Print the version of pkforth (`pkforth X.Y.Z`) and stop. The version is also in the first line of every generated file. |

**Assembling a file.** Given a `.asm` (or `.s`) file, pkforth only assembles it, for the processor of `--target`, into the `-o` file (the default: the source's name with `.bin`), with `-l` and `--name` as for a program ([chapter 13](13-the-assembler.md)). Its errors are `file:line: message` on stderr, with the exit status 1.

**Numbers** (ADDR, N, LEN) are decimal, or hexadecimal written `0x7B00`, `7B00h` or `$7B00`. A hexadecimal number without one of these marks is read as decimal, as far as it goes: `--dump 7B00 8` reads from address 7.

**`INCLUDE name`** looks for the file next to the file that includes it, then in each `-I` folder, in the order given; a URL or an absolute path is taken as it is. A name without an extension is tried as it is, then with `.fs`. See [`INCLUDE`](05-words.md#include).

**Output from code that runs at compile time** (`.`, `EMIT` or `.(` outside definitions) goes to stderr. With `--run`, the entry word's output goes to stdout, followed by a new line.

**Errors** are reported on stderr as `file:line:col: error: ...`. The compiler stops after 20 errors. The exit status is:

| Status | When |
|---|---|
| 0 | the file was written (or, with `--run`, the entry word ran) |
| 1 | a compile error, a source file that cannot be read, an assembly error (a program too large for the processor's memory, for one), or an uncaught THROW during `--run` |
| 2 | a usage error: no source file, an unknown option, target, `--comments` mode or `--float` format, `--fstack` outside 1 to 1000, `--float bcd` on a platform other than `g850` and `pc1500`, `--cpu` without `--run`, an output that would overwrite its input |

For example, with `src/prog.fs` holding `: MAIN 6 7 * . ;`, in a project:

```sh
pocket pkforth -- --run src/prog.fs                    # prints 42
pocket pkforth -- --size --comments code src/prog.fs -o small.asm
```

Called directly ([appendix A](A-pkforth-on-its-own.md)), the same are `pkforth --run src/prog.fs` and `pkforth --size --comments code src/prog.fs -o small.asm`.
