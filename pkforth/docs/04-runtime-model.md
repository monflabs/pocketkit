# 4. Runtime model

## 4.1 Registers and stacks

| Item | Where |
|---|---|
| Top of the data stack (TOS) | **HL** |
| Rest of the data stack | memory, through **SP** (as in Forth850) |
| Return addresses | on SP too: `call` pushes the return address on top of the data stack (see [4.3](#43-how-calls-are-compiled)) |
| Scratch registers | DE, BC and A are free between words; IX is used for return addresses |
| IY and the alternate registers | never used |
| Cells | 16 bits, little-endian; true is -1 |

At start-up the code at `--org` (shown for `--target g850`):
1. saves the SP of BASIC or the monitor,
2. sets SP to the top of the user area (the word at 7FFEh),
3. sets the memory return stack `rt_rp` to `--dstack` bytes below that, if the program needs one,
4. calls the entry word.

On exit it puts SP back, fills 7D00h–7DFFh with 0Dh (as Forth850 does when it quits) and returns.

Fixed buffers are at the same addresses as in Forth850: `PAD` = 7B00h and `TIB` = 7C00h. The pictured-number area is a 40-byte buffer of its own (`HOLD-AREA`).

## 4.2 Why SP is the data stack

On the Z80, SP is the only register with cheap one-byte push and pop. IX and IY have indexed addressing, but every access needs a prefix byte and a displacement, so moving a cell through them is several times slower:

| Operation | SP as the data stack | IX (or IY) as the data stack |
|---|---|---|
| Push the TOS | `push hl`: 11 T-states, 1 byte | `dec ix` / `ld (ix+0),h` / `dec ix` / `ld (ix+0),l`: 58 T-states, 8 bytes |
| Pop into DE | `pop de`: 10 T-states, 1 byte | `ld e,(ix+0)` / `ld d,(ix+1)` / `inc ix` / `inc ix`: 58 T-states, 8 bytes |
| Swap TOS with the next item | `ex (sp),hl`: 19 T-states | about 4 indexed loads and stores, around 80 T-states |

Data-stack traffic is far more frequent than calls, especially after inlining. So the fast stack goes to the data, and the cost of handling return addresses is accepted instead ([4.3](#43-how-calls-are-compiled)). Forth850 makes the same choice, and so does CamelForth on the Z80, which keeps its return stack in IX.

- **IY** is not used at all, for safety: firmware routines on many Z80 machines expect IY to be left alone, and leaving it untouched means ROM calls never need to save it. The alternate register set is left alone for the same reason.
- **IX** is free on this machine: the ROM interrupt handler doesn't touch it on its normal path and saves it on the serial path. So IX gets a better job than holding a stack pointer: it holds return addresses.
- **Interrupts:** the ROM's interrupt handler pushes onto SP. That is safe, because the free part of the data stack is below SP and the data is above it.

## 4.3 How calls are compiled

The difficulty is that `call` also pushes onto SP, so the return address lands on top of the data stack:

```
before the call:  HL = TOS, (SP) = 2nd item, 3rd, ...
after the call:   HL = TOS, (SP) = return address, 2nd item, ...
```

**In the caller.**
1. The virtual stack ([7.4](07-optimisations.md#74-virtual-stack-direct-compilation)) is put into its standard form: TOS in HL and everything else pushed on SP. Values the code generator was holding in DE, BC or as constants get pushed or loaded first.
2. Then a plain `call w_name` is emitted.
3. After the call, the generator assumes only that HL is the TOS. DE, BC and A may have been destroyed.

For example, `5 .` compiles to:

```
        push    hl          ; old TOS goes under
        ld      hl, 5       ; new TOS
        call    w_dot
```

**In the callee**, the compiler looks at the finished body and picks the cheapest way to get the return address out of the way. The class appears in the comment above the word (`[leaf]`, `[keep]`, `[ix]`, `[static]`, `[rstack]`):

| Class | When | Entry | Exit | Overhead (with the `call`) |
|---|---|---|---|---|
| **leaf** | Never touches the stack below the TOS and calls no Forth word (runtime routines are fine) | nothing | `ret` | 27 T-states |
| **keep** | Leaves the stack depth unchanged, takes at most the TOS, never looks at the stack by position (`DEPTH`, `PICK`, `SP@`) and cannot throw; it may call other words | nothing | `ret` | 27 T-states |
| **ix** | Uses the stack below the TOS but calls no Forth word | `pop ix` | `jp (ix)` | 39 T-states |
| **static** | Calls other words, not recursive | `pop ix` / `ld (w_X__ret),ix` | `ld ix,(w_X__ret)` / `jp (ix)` | 79 T-states |
| **rstack** | Recursive, directly or through a cycle in the call graph | return address moved to the memory return stack `rt_rp` | taken back from it, then `push` / `ret` | more |

- **leaf:** the return address can stay on the stack because the word never looks below HL, so `ret` finds it. `BUMP` (`X @ 1+ X !`) compiles to three instructions and `ret`.
- **keep:** the return address stays on the stack, under everything the word pushes. This needs to know how deep the word goes, so a global pass (`src/analyze/stackfx.c`) computes for every word the lowest depth it reaches, the depth at its exit, whether it looks at the stack by position and whether it can throw (`THROW`, `ABORT`, a BREAK check, `D>S`, or a word that can). The words it calls must be known too; a word becomes keep only when its own items above the return address balance on every path. A recursive `FIB` is keep: no `pop ix`, no frame, and every exit is `ret` (or `ret m` for an early exit).
- **ix:** once the return address is in IX, SP points straight at the data again, so `pop de` really gets the second item.
- **static:** the words it calls will overwrite IX, so it parks its own return address in a fixed memory cell. That is safe because a non-recursive word can't be active twice at once.
- **rstack:** a fixed cell would be overwritten by the inner call. This is the only case that uses a real return stack. Recursion detection is conservative: a word that calls `EXECUTE`, `CATCH` or a `DEFER` is treated as possibly calling every word whose xt has been taken.

**Nested calls and IX.** IX never causes a conflict, because it only holds the return address of the word that is running right now, and a word that is about to call another Forth word saves IX first:

| Class | Uses IX? | Calls other Forth words? | What protects its return address |
|---|---|---|---|
| leaf | no | no | it stays on the stack; `ret` |
| keep | no | yes | it stays on the stack, under the word's own items; `ret` |
| ix | yes | **no** | nothing can overwrite IX while this word runs |
| static | yes | yes | IX is copied to its own cell `w_X__ret` at entry and reloaded just before `jp (ix)` |
| rstack | yes | yes, possibly itself | the return address goes on the memory return stack `rt_rp` |

Leaf and ix words can sit at the bottom of a call chain but never in the middle of one, because they call no Forth words. Runtime routines are written to keep IX. So the only code that changes IX is the entry of another word. The words that call other words are static and rstack words, which have saved their IX by then, and keep words, which never use IX.

Here is a chain where MAIN calls A, A calls B, and B (an ix word) does some stack work:

| Step | IX | Saved return addresses |
|---|---|---|
| MAIN: `pop ix` / `ld (w_main__ret),ix` | MAIN's return | MAIN's in `w_main__ret` |
| MAIN: `call w_a`; A: `pop ix` / `ld (w_a__ret),ix` | A's return (into MAIN) | MAIN's, A's |
| A: `call w_b`; B: `pop ix` | B's return (into A) | MAIN's, A's |
| B: `jp (ix)`, back in A | B's (stale, not needed) | MAIN's, A's |
| A: `ld ix,(w_a__ret)` / `jp (ix)`, back in MAIN | A's | MAIN's |
| MAIN: `ld ix,(w_main__ret)` / `jp (ix)` | MAIN's | none |

The fixed cells act like a return stack spread across the words. That works because a non-recursive word can be active only once at a time, so each word needs only one cell. The edge cases:

- **Recursion:** if A could be re-entered while it is active, the inner A would overwrite `w_a__ret`. A can be re-entered directly, through a cycle such as A → B → A, or through `EXECUTE`, `CATCH` or a `DEFER`. The call-graph analysis finds every such case, and those words become rstack words.
- **Tail calls from an ix word:** `push ix` / `jp w_x` puts the return address back on the stack before jumping, so the callee finds it there as if it had been called normally.
- **THROW** abandons the active words without running their exits. Their `__ret` cells just hold stale values, which are overwritten the next time each word is entered. CATCH keeps its own frame on `rt_rp`.
- **Interrupts and ROM calls:** the ROM interrupt handler leaves IX alone on its normal path and saves it on the serial path. Runtime modules that call a ROM routine using IX save and restore it around that call.

**Other cases:**
- **Tail calls:** a call that is the last thing in a word becomes `jp w_name` in a leaf word, or `push ix` / `jp w_name` in an ix word. The callee then returns directly to the original caller.
- **Inlining:** most small words never get a call at all. Their body is copied in, and constants fold through them ([7.2](07-optimisations.md#72-inlining)). For example, `-5 CLAMP0` becomes `ld hl,0`.
- **Runtime routines** (`rt_emit`, `rt_mul`, `rt_type` and the others) don't follow the Forth convention. They take their arguments in registers, keep IX, and are called without putting the stack into standard form. For example, `'*' EMIT` is just `ld a,42` / `call rt_emit`.
- **EXECUTE** puts the xt in DE and calls `rt_exec_de`, which is `push de` / `ret`. The target is an ordinary word using the standard convention.
- **DEFER:** `call w_name` jumps into a 3-byte `jp target` stub in data memory, and `IS` rewrites that stub.

## 4.4 Return stack, loop parameters

- **`>R` cells, DO-loop index and limit** live in fixed memory cells (`w_X__r0`, `w_X__i0`, `w_X__l0`) in non-recursive words. In recursive words they live in the word's frame on the memory return stack.
- **In BC instead:** an innermost DO loop whose body calls no Forth word, and uses only operations that leave BC alone, keeps its index (or, when `I` is not used, its remaining count) in **BC**. A `>R` value used only by such code also stays in BC (see [7.6](07-optimisations.md#76-loops-and-the-return-stack)).
- **Balance:** the return stack must balance inside each word. A `>R` without its `R>`, or an `R>` that takes a value pushed by the caller, is a compile error.

## 4.5 Execution tokens, DEFER, CATCH

- **xt:** an execution token is the address of the word's code. `EXECUTE` is a `call` through it. A word whose xt is taken keeps the normal calling convention, so any word can be executed this way.
- **DEFER** words are a 3-byte `jp target` stub in the data area; `IS` and `DEFER!` overwrite the target. An unset DEFER jumps to `UNDEF`, which raises THROW -256.
- **CATCH** keeps a 6-byte frame on the memory return stack: the previous handler, the saved SP (with the whole data stack in memory, TOS included) and the return address. **THROW** with a non-zero code unwinds to the newest frame, restores SP and reads the TOS back from memory, so cells the xt changed keep their new values, as the Forth 2012 tests expect. The call to the xt puts its return address on that TOS cell; every word that can throw takes it off first, which is why a word that can throw is never of class keep.
  - An uncaught THROW prints `ERROR n` and leaves the program.
  - Codes -1 (`ABORT`), -2 (`ABORT"`) and -56 leave quietly, as in Forth850.

## 4.6 Output

`EMIT` is a port of Forth850's terminal output:
- an x/y cursor on the 24×6 screen,
- a lazy wrap: after column 23 is written the cursor stays at the end of the line, and the wrap happens only when the next character is printed,
- scrolling at the bottom,
- the control codes BS, TAB, LF, VT, FF, CR and 28–31 (cursor right, left, up and down).

`TYPE`, `.` and the rest all go through it. `AT-XY`, `X!`, `Y!`, `X@` and `Y@` read and set the cursor.

## 4.7 BREAK

Every backward branch (`AGAIN`, `UNTIL`, `REPEAT`, `LOOP`, `+LOOP`) tests the BREAK key with three instructions:

```
        in      a, (1Fh)
        add     a, a
        call    c, rt_break      ; THROW -28
```

The test costs 25 T-states when BREAK is not pressed. Code without loops pays nothing. `--no-break` removes the tests. A program can `CATCH` -28 to stop cleanly.

## 4.8 Platforms

The code generator emits plain Z80 code. Everything that depends on the machine is collected in one entry of the platform table in `src/platform.c`, chosen with `--target`:

| Field | `g850` (PC-G850V / PC-G850VS, the default) | `z80` (plain Z80) |
|---|---|---|
| Default load address | 0100h | 0100h |
| Start-up: set SP | `ld sp,(7FFEh)`, the top of the USER area | `ld sp,0`: the stacks at the top of the 64 KB |
| Exit, before returning to the caller | fill 7D00h–7DFFh with 0Dh | nothing |
| BREAK test on backward branches | `in a,(1Fh)` / `add a,a` / `call c,rt_break` | none (as with `--no-break`) |
| `PAD`, `TIB` | 7B00h, 7C00h | FB00h, FC00h |
| Runtime modules of its own | `rt/z80/targets/g850/`: `emit.asm` (EMIT, PAGE, AT-XY and the cursor, through the ROM's PUTCHR, RPTCHR, SCROLL and INSLN) and `brk.asm` (`rt_break`) | `rt/z80/targets/z80/console.asm`: `rt_emit` is `out (1),a` |

The `z80` target is the machine of pkforth's own tests: `tools/z80sim` emulates it ([chapter 10](10-testing.md)). Its EMIT has no cursor: a program that uses `AT-XY`, `X!`, `Y!`, `X@` or `Y@` does not compile ("no runtime module of target z80 provides rt_xy"), and `PAGE` sends a form feed (0Ch).

The other runtime modules, in `rt/z80/`, are plain Z80 and shared by all targets: multiplication and division, CATCH and THROW, MOVE and FILL, TYPE, the double-cell words and the uncaught-error message (which prints through `rt_emit`). The linker looks for a routine in the shared modules first, then in the target's.

The output includes no file. A target's modules define the ROM addresses they call: `emit.asm` has `PUTCHR equ 0BE62h` and the others. The PC-G850VS kit checks these values against its `Sharp-PC-850VS/inc/g850.inc` ([`Sharp-PC-850VS/forth/run_tests.py`](../../Sharp-PC-850VS/forth/README.md)).

Adding a Z80 machine takes:
1. an entry in `src/platform.c`;
2. a folder `rt/z80/targets/<name>/` with at least `rt_emit` (and `rt_xy` and `rt_break` if the machine has a cursor or a BREAK test);
3. an `-a target_<name>_modules rt/z80/targets/<name>/*.asm` group in the `Makefile`, and its declaration in `src/target.h`.

The front end, the analyser, the optimiser and the code generator need no change. Another processor would add a back end next to `src/z80/` and its own `rt/<cpu>/`.
