# 5. Numbers, strings, BASIC variables and the expression evaluator

This chapter shows how machine code uses the BASIC interpreter's number engine, its string
functions, its variables and its expression evaluator. With these routines a program can:

- compute with the same 10-digit BCD arithmetic as BASIC, including all scientific functions;
- convert between text, integers and BCD numbers;
- call LEN, MID$, STR$ and the other string functions;
- read and write BASIC variables, so that BASIC and machine code can exchange values;
- evaluate an expression typed as text, such as `SQR 2*3+A`.

The examples are in `examples/asm/exn_*.asm` and pass `python3 tools/runex.py exn`; the
token-scanner and buffer examples `exh_skip.asm` and `exh_bufs.asm` pass `runex.py exh`.
`examples/asm/exm_mathinc.asm` (`runex.py exm_mathinc`) runs the math.inc stubs that no exn
example calls. [Chapter 7.12](07-macros.md#712-the-mathinc-routines) lists every math.inc
routine and stub; this chapter explains what the ROM routines behind them do.

The exn examples include `inc/math.inc` **at the end of the file** (it contains code; it needs `g850.inc` and
`g850mac.inc` at the top). It holds a far-call stub `FN_xxx` for most routines outside bank 0
(built with the FSTUB macro from the vectors `V_xxx` in g850.inc) and five helpers:

| Helper | What it does |
|---|---|
| `LOADX` | copies the 8-byte number at HL into X |
| `STRX` | makes X a string descriptor from HL = address and A = length |
| `PUSHX` | pushes X onto the evaluator stack (for operators that take a left operand) |
| `PRINTX` / `PRINTS` | print number X / string X at row D, column E. PRINTX rounds X to 10 digits first and destroys X and all registers |

**Status words** in this chapter:

- **tested**: run on the emulator (rt850 with the real ROM). Examples or direct probes.
- **read from code**: disassembled, but not run.
- **unverified**: name or behaviour guessed.

## Summary

| Address | Name | Purpose | Status |
|---|---|---|---|
| **Numbers: core arithmetic (unpacked)** | | | |
| BEDD | FADD | X = X + Y | tested |
| BED7 | FSUB | X = Y − X | tested |
| BED1 | FMUL | X = X × Y | tested |
| BECB | FDIV | X = Y / X | tested |
| BEB9 / BEBF | FSQR / FSQRT | X = X², X = √X | tested |
| 818A / 81AC | UNPACKX / PACKX | X sign nibble ↔ 7F31h | tested |
| 81BB | ROUND10 | round X from 12 to 10 digits, as BASIC does | tested |
| **Numbers: packed routines** | | | |
| BE7A | FADDP | X = X + Y, packed | tested |
| BEC5 | FINT | INT (floor) | tested |
| BBAA | FCOS | COS | tested (direct probe) |
| 13:FF5E–FF91 | SIN COS TAN ASN ACS ATN LN LOG EXP TEN SQR CUR SQU CUB RCP FACT HYP MDF | one-argument functions | tested |
| 13:FF94 / FF97 / FF9A | POWSTK / DIVSTK / MULSTK | stack top ^ / × X | tested |
| 13:FF9D / FFA3 | SUBP / CALCOP | X = Y − X; X = Y op X | tested |
| 02:xxxx | ABS SGN DEG DMS RND NOT AND OR XOR MOD \ REC POL | bank-02 functions | tested |
| **Conversions** | | | |
| BBB0 | I2F | signed 16-bit → X | tested |
| BF37 | FTOUINT | X → 0..65535 | tested |
| BEFB / BD5A | FTOBYTE / NUM2INT | X → 0..255 | tested (`exn_tobyte.asm`) |
| BF55 | FTOBYTENZ | X → 1..255 | tested (`exn_tobyte.asm`) |
| BF31 | FTOINTM | X → integer, range mode in 7F32h | tested |
| BF7F | FTOLINE | X → line number 1–65279 (error 33h otherwise) | tested (chapter 9.1) |
| BF91 | STR2NUM | decimal text → X | tested |
| BD42 | HEXVAL | hex text → X | tested |
| BF85 | PRTVAL | X → fixed-format text at 7A80h | tested |
| BE17 | ROUNDX | round X to the USING decimals | tested |
| BD66 | USINGCLR | cancel the USING format (79F8h–79FBh = 0) | tested |
| BF4F | MUL16 | 16-bit multiply | tested |
| BF07 | BCDSHR | shift a BCD string right one digit | tested |
| BDE7 | XSWAPM | exchange X with the save slot 79C8h | tested |
| **Strings** | | | |
| 02:F44D / F431 / F35D | LEN / ASC / VAL | string → number | tested |
| 02:F452 / F4BC / F664 | CHR$ / STR$ / HEX$ | number → string | tested |
| 02:F53D / F5AF / F565 | LEFT$ / RIGHT$ / MID$ | substrings | tested |
| 02:C000 | `+` | concatenation (adjacent strings only) | tested |
| BB4D | OPEQ | `=` for numbers and strings | tested |
| 02:D6C3 D760 D6AA D68F D7DF | `<` `>` `>=` `<=` `<>` | comparisons | tested (`<` also on strings) |
| BF0D | CHKSTR | is X a string? | tested (`exn_tobyte.asm`) |
| **Variables and evaluator** | | | |
| BE95 | CLRVARS | BASIC CLEAR | tested |
| BF19 | VARNAME | parse a variable name | tested |
| BF13 | VARFIND | find a dynamic variable | tested |
| BEA1 | VARADDRP | parse a name, find or create the variable | tested |
| BE9B | VARADDR | as BEA1, name already parsed | tested (chapter 9.2) |
| BEEF | ARRADDR | address of an array element | tested (`exn_arraddr.asm`) |
| BEE3 | TOKENIZE | text → tokenised text | tested |
| BFBB | EVAL | evaluate a tokenised expression | tested |
| BBB6 | FTOSINT (was EVALINT) | X → signed 16-bit integer | tested (chapter 9.1) |
| BE41 | CLRTOKBUF | fill the token buffer 7D00h–7DFFh with 0Dh | tested |
| BF2B | SKIPSTMT | skip tokenised text to the end of the statement | tested |
| BF79 / BBD7 | SKIPLINE / SKIPEOL | skip tokenised text to the end of the line | tested |

---

## Part 1 — Numbers

### 5.1 The number format

A number is 8 bytes of BCD (see `research/850VS_DISCOVERY.md` 5.1):

```
byte 0     E2 E1        exponent hundreds | tens  (BCD)
byte 1     E0 S         exponent units | sign/flag nibble
bytes 2-7  12 mantissa digits, d.ddddddddddd x 10^E
```

- The exponent runs from −99 to 99. A negative exponent is stored as 1000 + E, so −1 is `99 9x`.
- The sign nibble is 0 for positive and 8 for negative. Bit 2 (value 4) marks a DMS
  (degrees-minutes-seconds) value.
- Zero is all zero bytes.
- The mantissa has 10 significant digits plus 2 guard digits. BASIC rounds to 10 digits after
  every operation (see ROUND10).

| Value | Bytes |
|---|---|
| 2 | `00 00 20 00 00 00 00 00` |
| −1.5 | `00 08 15 00 00 00 00 00` |
| 12.5 | `00 10 12 50 00 00 00 00` |
| 0.5 | `99 90 50 00 00 00 00 00` |
| 9E99 | `09 90 90 00 00 00 00 00` |
| π | `00 00 31 41 59 26 53 59` |

**Work registers** (8 bytes each): X at 7F10h, Y at 7F18h, Z at 7F20h, W at 7F28h. Most
routines take their argument in X and leave the result in X. Most also destroy Y, and many
destroy Z and W.

**String values** use the same 8 bytes: byte 4 = D0h, bytes 5/6 = address, byte 7 = length.
Bytes 0–3 are not used. See Part 2.

### 5.2 Two calling conventions: packed and unpacked

**Unpacked (core arithmetic).** FADD, FSUB, FMUL, FDIV, FSQR and FSQRT work on magnitudes:

- the sign nibble of X and Y must be 0;
- the signs are kept in **7F31h**: bit 0 = X, bit 1 = Y;
- the result is in X, its sign in 7F31h bit 0. Y is overwritten.

**Packed (everything else).** Signs stay in the nibbles, as in variables. This covers FADDP,
FINT, all bank-13 and bank-02 functions, the conversions, STR2NUM, HEXVAL and PRTVAL. These
routines unpack and repack internally.

**Converting**, bank 0, call directly:

| Address | Name (ours) | Effect | Status |
|---|---|---|---|
| 818Ah | UNPACKX | X sign nibble → 7F31h. **It writes the whole byte**: 7F31h becomes 0 or 1, so the Y bit is cleared. It also saves the flag nibble in 7740h. | tested |
| 81ACh | PACKX | 7F31h bit 0 → X sign nibble. Restores the DMS flag from 7740h. | tested |
| 81BBh | ROUND10 | Rounds the unpacked X from 12 to 10 digits (adds 50 to byte 7, clears it, normalises). Does nothing but clear byte 7 if 79BDh bit 0 is set. BASIC's evaluator calls it between UNPACKX and PACKX. | tested |

> Correction: `research/850VS_DISCOVERY.md` 9.1 guesses that 81BBh unpacks Y. It does not. It is the
> 10-digit rounding of X. Bank-0 819Eh packs Y (from 7F31h bit 1) and then X.

### 5.3 Errors

Every math routine returns **Cy = 1** on error and puts the BASIC error number, in BCD, in
**7F34h**. Always read the code from 7F34h. The bank-0/02 core routines also return it in A
(FDIV → A = 21h, FTOBYTE → A = 33h), but the bank-13 vectors leave A undefined (SQR −2 gave
A = 01h; LN −2 gave A = 41h).

| Code | Meaning | Example |
|---|---|---|
| 20h | overflow | 9E99² |
| 21h | division by zero | 1/0, RCP 0, FDIV with X = 0 |
| 22h | illegal argument | √−4, LN 0, FACT 0.5, ASN 2 |
| 31h | array not DIMed | ARRADDR (`exn_arraddr.asm`) |
| 32h | index out of range | ARRADDR (`exn_arraddr.asm`) |
| 33h | value out of range | integer conversions |
| 90h | type mismatch (number vs string) | conversions given a string |
| 10h | syntax error | EVAL |

Underflow returns 0 without an error.

Example: `examples/asm/exn_error.asm` (SQR −4 → 22, RCP 0 → 21, SQU 9E99 → 20).

### 5.4 Core arithmetic: FADD BEDD, FSUB BED7, FMUL BED1, FDIV BECB, FSQR BEB9, FSQRT BEBF

- **How to call:** direct CALL.
- **Inputs:** unpacked X (7F10h) and Y (7F18h), signs in 7F31h (5.2).
- **Outputs:**
  - FADD: X = X + Y
  - FSUB: X = **Y − X**
  - FMUL: X = X × Y
  - FDIV: X = **Y / X**
  - FSQR: X = X²
  - FSQRT: X = √X
  - The sign of the result is in 7F31h bit 0. Results keep 12 digits.
- **Destroyed:** Y, AF, BC, DE, HL.
- **Errors:** overflow 20h, division by zero 21h, √ of a negative number 22h.
- **Tested:** `research/tools/mathtest.py` (300+ random cases each), and `examples/asm/exn_unpacked.asm`.
- **Pitfall:** Y is overwritten by every operation. Reload it, and set or clear 7F31h bit 1,
  before the next operation.

Example: `examples/asm/exn_unpacked.asm` computes 10 / (−1.5 × 2.25):

```
        ld   hl, m15         ; X = -1.5 (packed)
        call LOADX
        call UNPACKX         ; 7F31h = 01h, X = 1.5
        ...                  ; Y = 2.25 (magnitude), 7F31h bit 1 = 0
        call FMUL            ; X = 3.375, sign bit 0 = 1
        ...                  ; Y = 10, res 1,(7F31h)
        call FDIV            ; X = Y / X
        call ROUND10         ; as BASIC does
        call PACKX           ; -2.962962963
```

### FADDP — BE7A

- **How to call:** direct CALL (far call to 13:FFA0h).
- **Inputs:** packed X and Y.
- **Outputs:** X = X + Y, packed.
- **Destroyed:** Y, all main registers.
- **Status:** tested. Used in `examples/asm/exn_int2txt.asm` to add 65536.

### FINT — BEC5

- **How to call:** direct CALL.
- **What it does:** INT, rounding toward −∞, on packed X: −2.5 → −3, 2.7 → 2.
- **Status:** tested (`examples/asm/exn_funcs.asm`).

### FCOS — BBAA

- **What it does:** COS of packed X in the current angle unit (7903h, 5.5). Same as `FN_COS`
  (far call 13:FF7Ch).
- **Output:** 12 digits, not rounded: COS 60 in DEG gives `99 90 50 00 00 00 00 01`
  (0.500000000001).
- **Status:** tested (direct rt850 probe).

### 5.5 Bank-13 function vectors

These are far calls to bank 13. Each one is a stub in math.inc, e.g.
`FN_SQR: CALL FARCALL / DEFB 13h / DEFW 0FF82h`. All values are packed. Full list:
`research/csv/bank13_vectors.csv`.

**One argument: X = f(X)** (all tested: the exn examples below and `exm_mathinc.asm`)

| Stub | Vector | Function | Stub | Vector | Function |
|---|---|---|---|---|---|
| FN_CUR | FF5E | ∛x | FN_TAN | FF79 | TAN |
| FN_SQU | FF61 | x² | FN_COS | FF7C | COS |
| FN_RCP | FF64 | 1/x | FN_SIN | FF7F | SIN |
| FN_TEN | FF67 | 10^x | FN_SQR | FF82 | √x |
| FN_HYP | FF6A | hyperbolic, see below | FN_MDF | FF85 | round to the USING format |
| FN_FACT | FF6D | x! | FN_CUB | FF88 | x³ |
| FN_ATN | FF70 | ATN | FN_EXP | FF8B | eˣ |
| FN_ACS | FF73 | ACS | FN_LOG | FF8E | log₁₀ |
| FN_ASN | FF76 | ASN | FN_LN | FF91 | ln |

- **Hyperbolic functions** share FF6Ah. The BASIC token in **7F0Ah** selects the function:
  8Ah HSN (sinh), 8Bh HCS, 8Ch HTN, 8Dh AHS, 8Eh AHC, 8Fh AHT.
- **Angle unit:** trigonometric functions use 7903h, bits 4–6: 10h RAD, 30h GRAD, 60h DEG
  (the boot default). The low bits of 7903h hold other flags, so change only bits 4–6:
  `LD A,(7903h) / AND 8Fh / OR 10h / LD (7903h),A`. Restore the old value afterwards.
- **Registers:** the stubs pass AF/BC/DE/HL through FARCALL. The outputs are whatever the
  target leaves; treat all registers as destroyed, and A as undefined on error.
- **12 digits:** the results keep the 2 guard digits; BASIC rounds to 10 digits only when
  it stores or prints. ACS 0.5 gives 59.9999999996 and COS 60 gives 0.500000000001
  (`exm_mathinc.asm`). Round with `UNPACKX / ROUND10 / PACKX` before you compare or print
  (PRINTX does it).
- **FN_MDF:** rounds X to (79FAh) − 1 decimal places when a USING format is active. With no
  USING (79FAh = 0) it does nothing. It skips DMS values.

**Two operands, packed**

| Stub | Vector | Operation |
|---|---|---|
| FN_SUBP | FF9D | X = Y − X |
| (FADDP) | FFA0 | X = X + Y |
| FN_CALCOP | FFA3 | X = Y op X, with op the character `+ - * /` in **796Dh** |
| FN_POWSTK | FF94 | X = (stack top) ^ X, pops the stack |
| FN_DIVSTK | FF97 | X = (stack top) / X, pops |
| FN_MULSTK | FF9A | X = (stack top) × X, pops |

FN_CALCOP is the simplest way to multiply or divide two packed, signed numbers. Its result is
rounded to 10 digits (the guard bytes are 00).

Examples:

- `examples/asm/exn_sqrtpi.asm`: √2 × π = 4.442882938, also stored in BASIC variable A.
- `examples/asm/exn_funcs.asm`: HSN 1, FACT 10, CUR −27, LOG 1E3, INT −2.5, SGN −7.
- `examples/asm/exn_trig.asm`: SIN 30 in DEG, SIN 0.5 in RAD, ATN 1 in GRAD (= 50).
- `examples/asm/exm_mathinc.asm`: every other stub (TEN, CUB, ACS, ASN, TAN, COS, EXP, LN,
  DIVSTK, MULSTK, SUBP, ABS, INT, RND, NOT, AND, OR, `\`, `>=`, `<=`, `<>`, REC, VAL).

### 5.6 The evaluator stack (left operands)

The binary operators ^ / × \ MOD AND OR XOR, the relational operators and the two-argument
functions take their **left operand from the evaluator stack** and the right one from X.

- **Location:** 8-byte slots at 7A00h. **79F5h** is the offset of the next free slot. It is
  10h when the stack is empty, so the first pushed value is at 7A10h and 79F5h becomes 18h.
- **Pushing:** `PUSHX` in math.inc copies X to 7A00h + (79F5h) and adds 8. The operator
  pops its operand.
- **Setup:** set 79F5h = 10h before you start, unless you are inside an EVAL.
- **Argument count:** REC, POL, LEFT$, RIGHT$ and MID$ also check the count in **79F2h**
  (2, or 3 for MID$).

**Bank-02 functions** (stubs in math.inc; all tested in `exn_stack.asm`, `exn_funcs.asm`, `exm_mathinc.asm`, `ex5_dmschk.asm` (DEG), except where a row says otherwise; see `research/csv/bank02_functions.csv`).
The binary ones take the left operand from the stack, as described above.

| Stub | Address | Operation |
|---|---|---|
| FN_ABS | 02:CAF1 | \|X\| |
| FN_SGN | 02:D674 | −1 / 0 / 1 |
| FN_INT | 02:CABE | INT (floor), as FINT BEC5h |
| FN_DEG | 02:C0F9 | dd.mmss → decimal degrees (30.5230 → 30.875) |
| — | 02:C11B | DMS: sets flag nibble 4; on an already-flagged value converts to dd.mmss; error 33h if \|X\| ≥ 10000 (chapter 11.2) |
| FN_RND | 02:C14A | random. X < 2 (also 1, 1.5, 0 and negative X): a fraction 0 < r < 1. X ≥ 2: an integer 1..INT X (RND 2.5 gave 1 and 2, RND 6 gave 1–6 in 150 calls). The seed (8 bytes at 7A78h) advances on each call. Tested by direct probes |
| FN_NOT | 02:D5FE | NOT 5 = −6 |
| FN_AND / FN_OR / FN_XOR | 02:D61D / D614 / D66B | bitwise, stack op X |
| FN_MOD | 02:FC16 | remainder with the sign of the dividend (−17 MOD 5 = −2) |
| FN_IDIV | 02:FBD7 | integer division `\` (÷0 → 21h) |
| FN_REC / FN_POL | 02:C17E / C197 | 79F2h = 2; first argument on the stack, second in X. Results go to X, variable Y (7808h) and variable Z (7800h). |
| — (`V_NCR` / `V_NPR`) | 02:D89D / D896 | NCR / NPR: 79F2h = 2, first argument on the stack, second in X. No math.inc stub: call them with `FARCALL` or the BFNN macro (chapter 7, `exm_bfn.asm`: NCR(5,2) = 10) |

Example: `examples/asm/exn_stack.asm` (2^10, −17 MOD 5, 12 XOR 10, POL(8,6)).

Other ways to reach the functions:

- **By token:** APPLYOP (02:FF13h, chapter 11.2) applies any function token or operator code
  to X and the stack. The BFN and BFNN macros (chapter 7) use it with the `TK_xxx` names in
  g850.inc.
- **DMS and DEG helpers:** `V_DMSFN`, `V_DEGFN`, `V_DMS2DEG`, `V_DEG2DMS` (bank 02) and
  `V_DMSCHK`, `V_DMSNORM`, `V_VDEG`, `V_DMSSTR`, `V_DMSSHOW` (bank 12) are in chapter 11.
- **Number-literal parser:** NUMLIT (BE4Dh, chapter 9.1) is STR2NUM entered one step later.

### 5.7 Integers and BCD

### I2F — BBB0

- **How to call:** direct CALL.
- **Inputs:** signed 16-bit integer **at 7F18h/7F19h** (not in HL).
- **Outputs:** packed X.
- **Unsigned values:** for a value ≥ 8000h, add 65536 with FADDP.
- **Status:** tested. Example: `examples/asm/exn_int2txt.asm`.

### FTOUINT BF37, FTOBYTE BEFB, NUM2INT BD5A, FTOBYTENZ BF55, FTOLINE BF7F, FTOINTM BF31

All six convert packed X to a 16-bit integer:

- the fraction is truncated toward zero;
- the result is in **HL and 7F18h/7F19h**, and also in DE except for FTOBYTE (which returns
  DE = 7F18h, the address);
- a value out of range gives Cy = 1 and 7F34h = 33h;
- a string in X gives 90h (except FTOLINE, which has no type check);
- X is destroyed.

Each routine writes a range mode into the low nibble of **7F32h**:

| Entry | Mode | Range |
|---|---|---|
| FTOUINT BF37 | 08h | 0..65535 |
| FTOBYTE BEFB | 0Ch | 0..255 (DE = 7F18h, the address, not the value) |
| NUM2INT BD5A | 0Ch | 0..255 (tested: 255 OK, 256 → 33h, string → 90h) |
| FTOBYTENZ BF55 | 04h | 1..255 |
| FTOLINE BF7F | 01h | 1..65279; no type check: a string is read as a number, not reported as 90h (tested) |
| FTOINTM BF31 | whatever 7F32h holds | see below |

**FTOINTM — BF31** uses the mode the caller put in 7F32h (low nibble). All tested (exn_intconv
and direct rt850 probes of every class, at 0 and at both ends of the range):

- **Bits 0–2 = range class**, which sets the upper limit.
- **Bit 3 = 1:** zero is allowed. Without bit 3 the lower limit is 1, even in class 0.

  | Class | Upper limit | Mode used by |
  |---|---|---|
  | 0 | 65535 | FTOUINT (08h: 0..65535) |
  | 1 | 65279 (line numbers) | FTOLINE (01h: 1..65279) |
  | 2 | 32767; mode 0Ah gives −32768..32767 | FTOSINT (0Ah) |
  | 3 | 32767 | — |
  | 4 or 5 | 255 | FTOBYTE, NUM2INT (0Ch: 0..255); FTOBYTENZ (04h: 1..255) |
  | 6 | 80 | — |
  | 7 | 22 | — |

- **Negative numbers** are accepted only in mode **0Ah**, which gives −32768..32767 as a
  two's-complement value, and then sets bit 7 of 7F32h (8Ah). In every other mode a negative
  X is an error 33h.

Example: `examples/asm/exn_intconv.asm` (−1234.7 → FB2Eh in mode 0Ah; 0 in mode 04h → error 33h).

### MUL16 — BF4F

- **Inputs:** BC = multiplier, (7F0Ah) = multiplicand.
- **Outputs:** HL = (7F0Ah) = product. Cy = 1 on overflow; the result is then undefined.
- **Status:** tested (300 × 200 = 60000; 300 × 300 → Cy).

### BCDSHR — BF07

- **What it does:** shifts C bytes starting at DE right by one BCD digit. A 0 comes in at the
  top and the last digit drops out (`10 12 34 56` → `01 01 23 45`).
- **Preserved:** AF.
- **Status:** tested.

### XSWAPM — BDE7

- **How to call:** direct CALL (bank 0, A909h).
- **What it does:** exchanges the 8 bytes of X (7F10h–7F17h) with the 8 bytes at
  **79C8h–79CFh**. SAVEANS (BE47h, chapter 9.4) writes a copy of each result there; the ANS
  key itself recalls 79A0h (chapter 9).
- **Outputs:** HL = 79D0h, DE = 7F18h, BC = 0, A = old byte 7F17h. Cy, Z and S are kept
  (the loop uses LDI).
- **Use:** a place to park X between ROM calls. Calling it twice restores both. What you
  leave there replaces the user's ANS value, so swap back before you return to BASIC.
- **Status:** tested. Example: `examples/asm/exh_bufs.asm` (X = 1.5 and 79C8h = 2.25 are
  exchanged).

### 5.8 Text and numbers

### STR2NUM — BF91

- **Inputs:** IX = **text − 1** (the parser pre-increments). Decimal literal with an optional
  E exponent.
- **Outputs:** packed X. IX is left on the last character consumed.
- **Errors:** Cy and 7F34h.
- **Notes:**
  - A leading `-` is not part of a literal (in BASIC it is an operator). Skip it, parse the
    digits, then set bit 3 of 7F11h if X ≠ 0.
  - An exponent of 3 digits is not an error: "1E100" gives 1 (X = `00 00 10 …`), Cy = 0,
    7F34h = 0, IX on the last `0` (tested by a direct probe). "1E99" gives 1E99.
- **Status:** tested. Example: `examples/asm/exn_parse.asm` ("12.5E3" → 12500 → FTOUINT 30D4h;
  "-0.75").

### HEXVAL — BD42

- **Inputs:** IX = text − 1, with the `&H` prefix already skipped.
- **What it does:** reads up to 10 hex digits as a **signed 40-bit** number and stops at the
  first non-hex character: "FFFF" = 65535, "FFFFFFFFFF" = −1.
- **Status:** tested. Example: `examples/asm/exn_hex.asm`.

For `&H` text, the BASIC function VAL (FN_VAL) handles the prefix: VAL "&H1F" = 31.

### PRTVAL — BF85

- **Inputs:** X. The USING format in 79F8h–79FAh.
- **Outputs:** 25 characters at 7A80h–7A98h, with the decimal point always at **7A8Bh**.
- **Without USING:** the 10 digits, the point and trailing zeros: 12345 →
  `      12345.000000000    `, 2 → `2.000000000`.
- **With USING:**
  - the decimals come from (79FAh) − 1;
  - the integer places come from 79F9h, **and the sign takes one of them**;
  - digits are **truncated**, not rounded;
  - a value that does not fit leaves the field blank (BASIC reports error 70 instead);
  - the comma flag is not applied here (PRINT inserts the commas later).
- **Status:** tested.

**USING format variables** (found by typing `USING "..."` in RUN mode on the emulator):

| Address | Meaning | `"###.##"` | `"##.##^"` | `"####,###.##"` |
|---|---|---|---|---|
| 79F8h | flags: 08h exponent `^`, 20h comma | 00 | 08 | 20 |
| 79F9h | number of `#` before the point | 03 | 02 | 07 |
| 79FAh | decimals + 1 (0 = no USING) | 03 | 03 | 03 |

To format like PRINT USING:

1. set 79F8h–79FAh;
2. call FN_MDF to round;
3. call PRTVAL;
4. print from 7A8Bh − (79F9h);
5. clear 79F8h–79FAh afterwards.

Example: `examples/asm/exn_using.asm` (`"#####.##"`: 3.14159 → `    3.14`, −2.675 → `   -2.68`,
1234.5 → ` 1234.50`).

### USINGCLR — BD66

- **How to call:** direct CALL (bank 0, AE17h).
- **What it does:** writes 0 to 79F8h–79FBh: the USING flags, the `#` count, the decimals
  (so "no USING" from now on) and 79FBh.
- **Outputs:** HL = 0. A and the flags are kept. Nothing else changes.
- **Notes:** this is step 5 of the recipe above in one call. USINGEND (BE86h) and USINGSAVE
  (BF8Bh, used by STR$) call it.
- **Status:** tested. Example: `examples/asm/exh_bufs.asm`.

### ROUNDX — BE17

- **What it does:** rounds X, half away from zero, to the USING decimals, and keeps a copy at
  7988h (−2.675 → −2.68).
- **Pitfall:** only valid while a USING format is active. With 79FAh = 0 it gives wrong
  results (−2.96… → −0). FN_MDF is the safer choice.
- **Status:** tested.

### STR$ for display text — 02:F4BC

STR$ (FN_STR) is the easiest "number → text" routine:

- **Output:** the same text BASIC prints, left-aligned, at 7E00h + (79F7h). X becomes a
  string descriptor.
- **Width:** at most 10 digit places. The leading 0 of `0.479425538` uses one place, exactly
  as on the BASIC display.
- **Pitfall 1: STR$ truncates.** Round X to 10 digits first (`UNPACKX / ROUND10 / PACKX`);
  PRINTX in math.inc does this.
- **Pitfall 2:** STR$ copies the USING bytes to 79D2h and clears 79F8h/79FAh (via BF8Bh;
  read from code).
- **Pitfall 3: the exponent flag sticks.** When STR$ chooses exponent form (`1.E 20`) it sets
  bit 0 of **79DFh** (FMTFLAGS) and does not clear it. Only the PRINT path (02:EF25h) clears
  bits 0–1. Every later STR$ then uses exponent form too: −0.5 gives `-5.E-01`. Clear the
  bits before each STR$ (`ld hl, 79DFh / ld a, (hl) / and 0FCh / ld (hl), a`), as PRINTX and the
  PRINTNUM macro do. Tested: `examples/asm/exm_numprint.asm`.
- **Status:** tested.

---

## Part 2 — Strings

### 5.9 String values

- **Descriptor** (in X, in Y, or in an evaluator-stack slot): byte 4 = **D0h**, bytes 5/6 =
  address, byte 7 = length (0–255). Bytes 0–3 are ignored. CHKSTR tests byte 4.
- **String buffer:** **7E00h–7EFFh**. **79F7h** holds the offset of the next free byte.
  - Routines that create text (CHR$, STR$, HEX$, EVAL of a variable or literal) write at
    7E00h + (79F7h) and advance it.
  - EVAL resets 79F7h to 0 when it starts.
  - LEN, ASC and VAL set 79F7h to the low byte of their argument's address, which frees the
    argument if it was the last thing in the buffer.
- **Text inside a BASIC variable:**
  - A fixed variable A$–Z$ is `F5h` plus up to 7 characters, padded with 00h. It shares the
    8 bytes of A–Z.
  - A dynamic `AB$` holds 16 bytes padded with 00h.
  - EVAL copies the variable's text into the buffer and returns a descriptor pointing there.

### CHKSTR — BF0D

- **Inputs:** X.
- **Outputs:** Cy = 1 if X is a number. Cy = 0 and Z = 1 if X is a string (7F14h = D0h).
- **Preserved:** A.
- **Status:** tested.

### 5.10 String functions

The BASIC function dispatch table is at 02:E5DC: one word per token from 80h, at
E5DC + 2·(t − 80h).

- **High byte bit 7 = 0:** the function takes a string. The real address is the word with
  bit 15 set, so ASC `7431` → 02:F431.
- **Words 0100h/0200h:** operators, or functions with several arguments that are dispatched
  elsewhere: LEFT$/RIGHT$/MID$ at 02:DFBC, and INKEY$.

There is **no INSTR** in this ROM.

All of these are far calls to bank 02 (stubs in math.inc). Status: tested on the emulator.

| Stub | Address | Input | Output |
|---|---|---|---|
| FN_LEN | 02:F44D | string X | X = length |
| FN_ASC | 02:F431 | string X | X = code of the first character (0 if empty) |
| FN_VAL | 02:F35D | string X | X = number (`"12.5"` → 12.5, `"&H1F"` → 31). It writes a 0Dh after the text temporarily and restores it. |
| FN_CHR | 02:F452 | number X (0..255) | 1-character string at 7E00h + (79F7h). CHR$ 0 → empty string, length 0 (tested, `exn_tobyte.asm`). |
| FN_STR | 02:F4BC | number X | text in the buffer (5.8) |
| FN_HEX | 02:F664 | number X | hex text without `&H` (255 → `FF`, 40000 → `9C40`) |
| FN_LEFT | 02:F53D | 79F2h = 2; string on the stack; n in X | the same address, length n |
| FN_RIGHT | 02:F5AF | 79F2h = 2; string on the stack; n in X | last n characters, **moved to the start of the source** |
| FN_MID | 02:F565 | 79F2h = 3; string, then start, on the stack; length in X | substring, **moved to the start of the source** |

Pitfalls:

- **RIGHT$ and MID$ overwrite their source.** They copy the result over the beginning of the
  argument text. In BASIC the argument is always a temporary copy in 7E00h. Give them a
  copy, never your only one.
- After LEFT$, RIGHT$ and MID$, 79F7h = (low byte of the source address) + result length.
  This assumes the source is in the 7E00h page.
- Numeric arguments are range-checked like FTOBYTE: 0..255, error 33h.

Example: `examples/asm/exn_strfn.asm` (LEN, MID$, LEFT$ + CHR$, ASC, RIGHT$).

### 5.11 Concatenation and comparison

### `+` for strings — 02:C000 (FN_CONCAT)

- **Inputs:** left string on the stack, right string in X.
- **What it does:** it **does not copy** anything. It returns the left address with the sum of
  the lengths, so the right string must start where the left one ends. EVAL guarantees this
  by copying every operand into 7E00h in order.
- **Numbers:** with two numbers, it adds them (read from code: it calls FADDP).
- **Status:** tested.

### OPEQ — BB4D, and the other relational operators

- **Inputs:** left operand on the evaluator stack (popped), right operand in X.
- **Outputs:** X = −1 (true) or 0 (false).
- **Strings** are compared byte by byte, lengths included. A string against a number gives
  error 90h.
- **Other operators** (bank 02, stubs in math.inc): `<` FN_LT 02:D6C3, `>` FN_GT 02:D760,
  `>=` FN_GE 02:D6AA, `<=` FN_LE 02:D68F, `<>` FN_NE 02:D7DF. Inside the evaluator they use
  the internal codes 3Ch, 3Eh, 61h, 62h and 63h; `=` is 3Dh.
- **Status:** `=`, `<` (strings) and `>` (numbers) tested in `exn_strcmp.asm`; `>=`, `<=` and
  `<>` on numbers in `exm_mathinc.asm`. The other operators on strings are read from code.

Example: `examples/asm/exn_strcmp.asm` ("GOOD " + "MORNING", "ABC" = "ABC", "ABC" < "ABD",
3 > 5).

---

## Part 3 — BASIC variables and the expression evaluator

### 5.12 Fixed variables A–Z

- **Layout:** 8 bytes each, **Z at 7800h … A at 78C8h**. The address of v is
  **78C8h − 8·(v − 'A')**.
- **Numbers** are packed.
- **Strings:** A$ uses the same 8 bytes as `F5h` + up to 7 characters + 00h padding
  (confirmed by typing `A$="HI"` → `F5 48 49 00 00 00 00 00`).
- **Exchanging values:** this is the simplest way for BASIC and machine code to swap values.
  BASIC sets A, then `CALL`s the program; the program writes B and C$.
- **Check before reading:** check for F5h first, so a string is not read as a number.

Example: `examples/asm/exn_vars.asm` (B = A × 2, C$ = "HI").

### 5.13 Dynamic variables (AB, AB$, arrays)

The table grows **down** from 7700h. **79FCh/79FDh** points to the lowest entry. CLEAR sets it
back to 7700h. The emulator shows this entry format (it corrects the type bits given in
`research/850VS_DISCOVERY.md` 5.3):

| Offset | Content |
|---|---|
| +0 | first name character |
| +1 | second character, or 00h. **+40h** for a two-letter string (`AB$` → 82h); **20h** for a one-letter string (in this table only as an array: `D$(` → A0h); **+80h** for an array (`C(` → 80h). The additions wrap at 8 bits: `AB(` → C2h, `AB$(` → 02h (VARNAME, tested) |
| +2/+3 | big-endian length of the rest: 000Bh numeric, 0013h string, 3 + n·size for arrays |
| +4 | arrays: the **last** dimension: n for `DIM X(n)`, m for `DIM X(n,m)`; 0 otherwise |
| +5 | arrays: the first dimension n of `DIM X(n,m)`; 0 for 1-D |
| +6 | element size: 08h numeric, 10h string |
| +7 | data: 8-byte number, or 16 bytes of text padded with 00h; for arrays, the elements row by row: the **last** index varies fastest, so X(i,j) is element i·(m+1) + j |

Examples from the emulator: `AB=12.5` → `41 42 00 0B 00 00 08 | 00 10 12 50 00 00 00 00`;
`AB$="QWE"` → `41 82 00 13 00 00 10 | 51 57 45 00 …`; `DIM C(3)` → `43 80 00 23 03 00 08 | …`; `DIM M(1,2)` → `4D 80 00 33 02 01 08 | …`, with M(0,1) the second element and M(1,0) the fourth (tested, `exm_callarr.asm`).

### CLRVARS — BE95

- **What it does:** BASIC CLEAR. Zeroes 7800h–78CFh, sets 79FCh = 7700h and masks 79D8h.
- **Status:** tested.

### VARNAME — BF19

- **Inputs:** IX = text − 1.
- **Outputs:**
  - 7F0Ah = first character, 7F0Bh = second character with the type bits above.
  - 7F33h bit 4 = fixed variable (single letter), bit 2 = string, bit 3 = array.
  - IX is left on the last character of the name.
- **Errors:** Cy and error 10h for something that is not a name.
- **Status:** tested ("AB" → 41 42; "AB$" → 41 82, 7F33 bit 2; "A$" → 41 20, bits 4 + 2).

### VARFIND — BF13

- **Inputs:** 7F0Ah/7F0Bh, as VARNAME leaves them.
- **Outputs:** Cy = 1 if not found. Otherwise IX = HL = **entry + 1** (the second name byte),
  so the value is at **IX + 6**.
- **Notes:** dynamic table only, not A–Z.
- **Status:** tested.

### VARADDRP — BEA1 (and VARADDR — BE9B)

VARADDRP parses a name (VARNAME) and then locates the variable. BE9B does the same without the
parse, for a name already in 7F0Ah/7F0Bh and 7F33h (tested, chapter 9.2).

- **Inputs:** IX = text − 1. Set **7F33h bit 1** to create the variable if it is missing.
  Set the whole byte (7F33h = 02h, or 00h), not only bit 1. Bits left by the last evaluation
  (read, fixed, string) change the result: a stale "read" bit loads the old value into X, and
  a stale "fixed" bit made `AB$` resolve to `S$` (tested, `exm_callret.asm`).
- **Outputs:**
  - **IY = HL = address of the value − 1**, for fixed variables (78C7h for A) and dynamic
    ones alike.
  - For dynamic variables, A = element size.
  - A missing name with bit 1 clear returns Cy = 0, Z = 1, A = 0, IY unchanged (tested on
    VARADDR, and on VARADDRP by a direct probe).
- **Creating:** a new entry is put below (79FCh) and filled with zeros: 8 bytes for a number,
  16 for a string. Running out of memory gives an error (read from code).
- **Notes:** VARADDRP does not load X.
- **Status:** tested.

Example: `examples/asm/exn_dynvar.asm` (CLEAR, create AB = 12.5 and AB$ = "XYZ", find them again).

### ARRADDR — BEEF

- **Inputs:**
  - 7F0Ah/7F0Bh = array name, the second byte with the array bit (+80h; `M(` → `4D 80`);
  - **79D0h = the last index** (j of `M(i,j)`, or i of a 1-D `C(i)`);
  - **79D1h = the first index** (i of `M(i,j)`; 0 for a 1-D array);
  - 7F33h = 0.
- **Outputs:** Cy = 0, IX = IY = element address − 1, A = element size (8 or 16).
- **Errors:** Cy = 1 and 7F34h: index > DIM → 32h; array not DIMed → 31h.
- **Status:** tested. `examples/asm/exn_arraddr.asm` builds `DIM M(1,2)` with M(i,j) = 10i + j
  and reads M(1,2) = 12 and M(0,1) = 1, then gets 32h for M(2,0) and 31h for an undimmed N.
  Also tested with `DIM C(3)`, `C(1)=7` typed in BASIC: index 1 → IY = 76E7h, the value 7 at
  76E8h.
- **Creating an array:** DIM cannot be run through EVAL, but custom code can call the DIM
  statement handler directly with far call 01:FFC4h (V_DIMST, chapter 11.1, `ex1_dim.asm`).

### 5.14 Evaluating an expression typed as text

EVAL works on **tokenised** text: keywords must be `FEh code`. Untokenised `SQR` gives
error 10. So the minimal sequence is:

```
        ld   ix, text - 1      ; "SQR 2*3+A", 0Dh
        ld   iy, 7D00h - 1     ; destination: BASIC's tokenised-input buffer
        call TOKENIZE          ; 7D00h = FE 94 32 2A 33 2B 41 0D
        ret  c
        ld   ix, 7D00h - 1
        call EVAL              ; X = SQR 2*3+A
```

### TOKENIZE — BEE3

- **How to call:** direct CALL (far call to 01:D8FB).
- **Inputs:** IX = source − 1, ending with 0Dh. IY = destination − 1.
- **Outputs:** tokenised text ending with 0Dh. IX is left at the end of the source; IY points
  at the 0Dh in the destination.
- **Pitfall:** the destination counter is 8 bits (it uses E), so the output **must not cross
  a 256-byte page**. Use 7D00h, or any page-aligned buffer.
- **Notes:** handles spaces, quoted strings, `'` comments, `:`, `&H`, `*labels` and line
  numbers.
- **Errors:** Cy and 7F34h on error.
- **Status:** tested.

### EVAL — BFBB

- **How to call:** direct CALL.
- **Inputs:** IX = tokenised expression − 1.
- **Outputs:** X = the result, as a number or a string descriptor. IX is left on the last
  character consumed; evaluation stops before `,`, `:` or 0Dh, so (IX + 1) is the terminator.
- **Errors:** Cy = 1 and the code in 7F34h: `1/0` → 21h, `2*)` → 10h.
- **Side effects:**
  - resets the evaluator stack (79F5h = 10h) and the operator stack (79D6h = 50h);
  - resets 79F2h = 1;
  - resets the string buffer (79F7h = 0), unless 7F37h bit 6 is set. EVAL clears that bit,
    so set it again before each call that must keep the buffer (tested by a direct probe:
    with 79F7h = 40h and bit 6 set, `CHR$ 65+"B"` was built at 7E40h);
  - rounds numeric results to 10 digits.
- **Notes:** reads fixed and dynamic variables, arrays, and every function.
- **Status:** tested (`SQR 2*3+A` with A = 5 → 9.242640687; `MID$("HELLO",2,3)+CHR$33` →
  "ELL!").

Example: `examples/asm/exn_eval.asm`.

### FTOSINT — BBB6 (named EVALINT before)

Converts X to a **signed** 16-bit integer (FTOINTM with mode 0Ah); it does not evaluate text.
Result in HL = DE = (7F18h); Cy = 1 with error 33h out of range, 90h for a string. Tested; details
in chapter 9.1.

### CLRTOKBUF — BE41

- **How to call:** direct CALL (bank 0, 94E4h).
- **What it does:** fills the tokenised-line buffer **7D00h–7DFFh** with 0Dh (256 bytes;
  7E00h is not touched).
- **Outputs:** HL = 7DFFh, DE = 7E00h, BC = 0. A is kept.
- **Use:** an empty, terminated token buffer before TOKENIZE or before building tokens by
  hand. Every byte is a line end, so a scanner that runs past your data stops at once.
- **Status:** tested. Example: `examples/asm/exh_bufs.asm`.

### 5.15 Skipping through tokenised text

The interpreter steps over statements and lines with three scanners. All work on tokenised
text (keywords `FEh xx`, line references `1Fh hi lo`, as stored in a program line or made by
TOKENIZE).

### SKIPSTMT — BF2B

- **How to call:** direct CALL (far call to 02:E9F1h).
- **Inputs:** IX = the byte **before** the first byte to scan (the interpreter's "last byte
  consumed" convention).
- **Outputs:** IX = HL = the byte before the terminator; A = the terminator: `:` (3Ah) outside
  quotes, or 0Dh. Z = 1, Cy = 0. C = number of `"` seen.
- **What it does:** a `:` between quotes does not count. `FEh xx` is skipped as two bytes and
  `1Fh hi lo` as three, so an operand byte that equals 0Dh, 3Ah or 22h never stops the scan.
- **Preserved:** B, DE, IY (tested).
- **Next statement:** after the call, IX + 1 is the terminator. If A = 3Ah, `INC IX` and call
  again to skip the next statement.
- **Status:** tested. Example: `examples/asm/exh_skip.asm`.

### SKIPLINE — BF79 and SKIPEOL — BBD7

- **How to call:** direct CALL. Both entries jump to the same code (02:EC11h).
- **Inputs:** IX = the byte before the first byte to scan.
- **Outputs:** IX = HL = the byte before the 0Dh at the end of the line; A = 0Dh, Z = 1,
  Cy = 0.
- **What it does:** as SKIPSTMT, but only 0Dh ends the scan; `:` and quotes are ordinary bytes.
  `FEh xx` and `1Fh hi lo` are skipped whole.
- **Preserved:** BC, DE, IY (tested).
- **Notes:** to reach the next program line, add 2 to IX (the 0Dh, then the next line's number
  high byte).
- **Status:** tested. Example: `examples/asm/exh_skip.asm`. Results on
  `A$="X:Y":GOTO 3386:PRINT` (3386 = 0D3Ah, stored as `1F 0D 3A`): SKIPSTMT stops on the
  closing quote, then on the `3A` of the line reference; SKIPLINE stops before the final 0Dh.

---

## Example index

| File | Shows |
|---|---|
| `exn_sqrtpi.asm` | √2 × π with FN_SQR and FN_CALCOP, store in A, print |
| `exn_unpacked.asm` | FMUL/FDIV with UNPACKX/PACKX/ROUND10 |
| `exn_parse.asm` | STR2NUM with a manual minus sign, FTOUINT |
| `exn_hex.asm` | HEXVAL, FTOUINT |
| `exn_int2txt.asm` | I2F, unsigned via FADDP, STR$, HEX$ |
| `exn_using.asm` | USING format, MDF, PRTVAL |
| `exn_trig.asm` | angle units, SIN, ATN |
| `exn_funcs.asm` | HSN via 7F0Ah, FACT, CUR, LOG, INT, SGN |
| `exn_error.asm` | Cy and 7F34h error codes |
| `exn_stack.asm` | evaluator stack: ^, MOD, XOR, POL |
| `exn_intconv.asm` | FTOINTM modes, MUL16, BCDSHR |
| `exn_strfn.asm` | LEN, MID$, LEFT$, CHR$, ASC, RIGHT$ |
| `exn_strcmp.asm` | concatenation, OPEQ, `<`, `>` |
| `exn_vars.asm` | fixed variables A, B, C$ |
| `exn_dynvar.asm` | CLRVARS, VARADDRP (create), VARNAME, VARFIND |
| `exn_arraddr.asm` | ARRADDR on a 2-D array: index order, errors 32h and 31h |
| `exn_tobyte.asm` | FTOBYTE, NUM2INT, FTOBYTENZ, CHKSTR, CHR$ 0 |
| `exn_eval.asm` | TOKENIZE + EVAL of typed expressions |
| `exh_bufs.asm` | CLRTOKBUF, USINGCLR, XSWAPM |
| `exh_skip.asm` | SKIPSTMT, SKIPLINE, SKIPEOL over quotes, tokens and line references |
| `exm_mathinc.asm` | the math.inc stubs not called above |
