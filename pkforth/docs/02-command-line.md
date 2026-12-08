# 2. Command line

```
pkforth [options] prog.fs [-o out.asm]
```

| Option | Meaning |
|---|---|
| `-o FILE` | Output file. The default is `prog.asm` next to the source. |
| `--entry WORD` | The word to run. The default is `MAIN`; without a `MAIN`, the last colon definition. |
| `--target NAME` | The machine to compile for (see [4.8](04-runtime-model.md#48-platforms)). `g850` (the default) is the PC-G850V and PC-G850VS; `z80` is a plain Z80 with a console on I/O port 1, the machine of pkforth's own tests. `--target help` lists the targets. |
| `--org ADDR` | Load address. The default is the target's, `0100h` for both `g850` and `z80`. Accepts `0x..`, `..h` or decimal. |
| `--dstack N` | Bytes reserved for the data stack. The default is 256. |
| `--rstack N` | Bytes for the memory return stack, used only by recursive words and CATCH. The default is 128. |
| `--bstack N` | Numbers on the B-stack of BASIC's numbers, 8 bytes each ([5.1.10](05.1-g850-words.md#5110-basics-numbers), `--target g850`). The default is 16 (128 bytes). Only a program that uses BASIC's numbers has a B-stack. |
| `--no-break` | Leave out the BREAK-key checks (see [4.7](04-runtime-model.md#47-break)). |
| `--size` | Smaller code, slightly slower: a `jp` becomes `jr` where its target is certainly in reach ([7.1.10](07.1-z80-optimisations.md#7110-assembly-peephole)), the floating-point words `F+` `F-` `F*` `F/` and the conversions are calls to shared routines instead of inline code ([7.1.8](07.1-z80-optimisations.md#718-floating-point)), and a loop over a table of cells with a variable count is not compiled twice ([7.1.6](07.1-z80-optimisations.md#716-loops-and-the-return-stack)). The effect on the benchmarks is in [7.2](07.2-g850-performance.md). |
| `--comments MODE` | How much Forth source goes into the asm as comments: `none`, `lines` (the default: each source line once) or `code` (also the exact Forth words above each piece of code they generate). See [8.1](08-reading-the-output.md#81-source-comments). |
| `--no-opt` | Turn off the IR optimiser: no inlining, folding or IR peepholes. The back end still uses its virtual stack. |
| `-I DIR` | Add a directory to the `INCLUDE` search path. The source file's own directory is always searched. |
| `--dump-ir` | Print the optimised IR of every compiled word on stderr. |
| `--run` | Do not generate code. Instead, run the entry word in the compiler's own evaluator and print its output on stdout. Useful for checking a program on the PC. |
| `--dump ADDR LEN` | With `--run`: afterwards, print LEN bytes of the simulated memory from ADDR, in hex. |
| `--version` | Print the version of pkforth (`pkforth 0.1.0`) and stop. The version is also in the first line of every generated file. |

Errors are reported as `file:line:col: error: ...`, and pkforth exits with status 1. Output from compile-time code (`.`, `EMIT`, `.(`) goes to stdout or stderr.
