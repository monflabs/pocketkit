# 2. Command line

```
pkforth [options] prog.fs [-o out.asm|out.bin|out.8xp|out.9xz]
pkforth [options] prog.asm -o out.bin
```

With the `pocket` command, these options go in the project's `pocket.json`, as a list: `"pkforth": ["--dstack", "512", "--size"]`. `pocket build` and `pocket test` pass them to pkforth, followed by the source's own `\ pkforth` lines ([chapter 9](09-testing-programs.md#92-directives)). `--target` is always the project's, so it does not go there. `pocket pkforth -- ARGS` runs pkforth itself with those options and ARGS. Calling pkforth without `pocket` is in [appendix A](A-pkforth-on-its-own.md).

Options and the file name can come in any order. With no file, or with an option it does not know, `pkforth` prints its list of options and stops. That list is the table below.

| Option | Meaning |
|---|---|
| `-o FILE` | Output file, by its extension: `.asm` the assembly, `.bin` the program's bytes, `.8xp` a TI-84 Plus CE program ([10.6](platforms/ti84ce.md)), `.9xz` a TI-92 Plus program ([10.8](platforms/ti92p.md)). pkforth assembles its output itself in every case ([chapter 15](15-the-assembler.md)). The default is the source's name with `.asm` instead of its extension, in the same folder: `pkforth src/prog.fs` writes `src/prog.asm`. |
| `-l FILE` | Also write a listing of the assembly: each line with its address and its bytes. |
| `--name NAME` | The program's name on a calculator (`.8xp`: 1 to 8 capitals or digits; `.9xz`: 1 to 8 lower-case letters or digits). The default is the output file's name. |
| `--entry WORD` | The word to run. The default is `MAIN`; without a `MAIN`, the last colon definition of the program (not of the prelude). The entry word must be a colon definition. |
| `--target NAME` | The machine to compile for (see [4.8](04-runtime-model.md#48-platforms)). `g850` (the default) is the PC-G850V and PC-G850VS; `z80` is a plain Z80 with a console on I/O port 1, the machine of pkforth's own tests; `ez80` the same with an eZ80 in ADL mode and 24-bit cells; `ti84ce` the TI-84 Plus CE ([10.6](platforms/ti84ce.md)); `m68k` a plain 68000 with 32-bit cells ([10.7](platforms/m68k.md)); `ti92p` the TI-92 Plus ([10.8](platforms/ti92p.md)); `lh5801` a plain LH5801 with 16-bit cells, high byte first ([10.9](platforms/lh5801.md)); `pc1500` the Sharp PC-1500 and PC-1500A ([10.10](platforms/pc1500.md)). Upper or lower case. `--target help` lists the targets. |
| `--org ADDR` | Load address. The default is the target's, `0100h` for both `g850` and `z80`. |
| `--dstack N` | Bytes reserved for the data stack. The default is 256. |
| `--rstack N` | Bytes for the memory return stack, used only by recursive words and CATCH. The default is 128. |
| `--float FORMAT` | The floating-point numbers ([5.12](05-words.md#512-floating-point)): `f32`, the default, IEEE 754 single precision, two cells on the data stack; `f32-stack`, the same on a float stack of their own; `f64`, IEEE 754 double precision, four cells on the data stack; `f64-stack`, the same on a float stack; `bcd`, BASIC's 10-digit decimal numbers on a float stack ([10.2.10](platforms/g850-words.md#10210-basics-numbers)), with `--target g850` only. The float words work with each; BASIC's functions (`FSQRT`, `FSIN`…) need `bcd`. |
| `--fstack N` | Floats on the float stack of `--float f32-stack` (two cells each, 4 bytes with 16-bit cells), `f64-stack` (four cells each) or `bcd` (8 bytes each), 1 to 1000. The default is 16. Only a program that uses floats has a float stack. |
| `--no-break` | Leave out the BREAK-key checks (see [4.7](04-runtime-model.md#47-break)). `--target z80` never has them. |
| `--size` | Smaller code, slightly slower: a `jp` becomes `jr` where its target is certainly in reach ([12.10](12-z80-optimisations.md#1210-assembly-peephole)), the floating-point words `F+` `F-` `F*` `F/` and the conversions are calls to shared routines instead of inline code ([12.8](12-z80-optimisations.md#128-floating-point)), and a loop over a table of cells with a variable count is not compiled twice ([12.6](12-z80-optimisations.md#126-loops-and-the-return-stack)). The effect on the benchmarks is in [10.3](platforms/g850-performance.md). |
| `--comments MODE` | How much Forth source goes into the asm as comments: `none`, `lines` (the default: each source line once) or `code` (also the exact Forth words above each piece of code they generate). See [8.1](08-reading-the-output.md#81-source-comments). |
| `--no-opt` | Turn off the IR optimiser: no inlining, folding or IR peepholes. The back end still uses its virtual stack. |
| `-I DIR` | Add a folder to the `INCLUDE` search path. May be repeated. |
| `--dump-ir` | Print the IR of every compiled word on stderr: after the optimiser, or before it with `--no-opt`. |
| `--run` | Do not generate code. Instead, run the entry word in the compiler's own evaluator and print its output on stdout. Useful for checking a program on the PC. Machine words ([4.8](04-runtime-model.md#machine-words)) cannot run there. |
| `--dump ADDR LEN` | With `--run`: afterwards, print LEN bytes of the simulated memory from ADDR, in hex, on one line. Without `--run` it does nothing. |
| `--cpu NAME` | With `--run`: run with the cells of another processor instead of the target's: `eval24` (24 bits) or `eval32` (32 bits, high byte first). These test CPUs have no back end; pkforth's tests use them to check the compiler for processors to come ([14](14-testing-the-compiler.md#other-cell-widths)). Without `--run` it is an error. |
| `--version` | Print the version of pkforth (`pkforth 0.8.0`) and stop. The version is also in the first line of every generated file. |

**Assembling a file.** Given a `.asm` (or `.s`) file, pkforth only assembles it, for the processor of `--target`, into the `-o` file (the default: the source's name with `.bin`). It takes the syntax of pkforth's output for that processor ([chapter 15](15-the-assembler.md)). Its errors are `file:line: message` on stderr, with the exit status 1.

**Numbers** (ADDR, N, LEN) are decimal, or hexadecimal written `0x7B00`, `7B00h` or `$7B00`. A hexadecimal number without one of these marks is read as decimal, as far as it goes: `--dump 7B00 8` reads from address 7.

**`INCLUDE name`** looks for the file in this order:
1. `name` as given, relative to the current folder;
2. each `-I` folder, in the order given;
3. the folder of the main source file.

**Output from code that runs at compile time** (`.`, `EMIT` or `.(` outside definitions) goes to stderr. With `--run`, the entry word's output goes to stdout, followed by a new line.

**Errors** are reported on stderr as `file:line:col: error: ...`. The compiler stops after 20 errors. The exit status is:

| Status | When |
|---|---|
| 0 | the file was written (or, with `--run`, the entry word ran) |
| 1 | a compile error, a source file that cannot be read, an assembly error (a program too large for the processor's memory, for one), or an uncaught THROW during `--run` |
| 2 | a usage error: no source file, an unknown option or `--comments` mode, an unknown target |

For example, with `src/prog.fs` holding `: MAIN 6 7 * . ;`, in a project:

```sh
pocket pkforth -- --run src/prog.fs                    # prints 42
pocket pkforth -- --size --comments code src/prog.fs -o small.asm
```

Called directly ([appendix A](A-pkforth-on-its-own.md)), the same are `pkforth --run src/prog.fs` and `pkforth --size --comments code src/prog.fs -o small.asm`.
