#!/usr/bin/env python3
"""Make pkforth's floating-point runtime from Forth850's library (rt/z80/ext/forth850/mathr.asm).

    python3 pkforth/tools/fmath.py           # write rt/z80/fmath_*.asm and src/fmath_code.c
    python3 pkforth/tools/fmath.py --check   # exit 1 if they are not what this script makes

mathr.asm is written for the asz80 assembler. This script translates it to z88dk-z80asm
syntax without changing what the code does, instruction for instruction:
  - the conditional assembly is resolved for Forth850's configuration (the settings at the
    top of mathr.asm: round to nearest, ties to even) and the macros are expanded;
  - every label gets the prefix rt_m_ (local labels N$ become rt_m_<routine>_N), so that
    the names cannot clash with a program's and pkforth's linker sees them as runtime names;
  - a relative jump (jr) to a routine in another module becomes the same absolute jump (jp),
    since the linker may place the modules anywhere (fmul's jumps to fzero: 4 bytes more);
  - the routines are split into modules (MODULES below), each with ";! provides:" and
    ";! needs:" lines, so that a program includes only what it uses. A module never falls
    through into the next one (checked).
The modules are then assembled together at ORG, by pkforth, into src/fmath_code.c: the
machine code and the address of each routine, which the compiler runs on its Z80 emulator
(src/fmath.c) to compute float literals and floating-point words at compile time with
exactly the code the program runs.

The generated files are in the repository (pkforth must exist to make them again); the
tests run this script with --check.
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
SRC = os.path.join(FORTH, "rt", "z80", "ext", "forth850", "mathr.asm")
RT = os.path.join(FORTH, "rt", "z80")
CODE_C = os.path.join(FORTH, "src", "fmath_code.c")
ORG = 0x4000
PREFIX = "rt_m_"

# module name: the routines (global labels of mathr.asm) it holds, in source order
MODULES = [
    ("fadd", "fneg fabs fsubx fsuby fadd add subtract aligned addaligned shiftright shiftrightmant "
             "finalizerounda finalizeroundc finalizec finalizea roundtoeven roundtoaway resubtract "
             "subaligned normalize fzero"),
    ("fmul", "fmul outofrange"),
    ("fdiv", "fdivx fdivy"),
    ("fconv", "ftoi inegate itof ftrunc ffloor fround"),
    ("fpow10", "fpow10 pow10 mulpow10 powers"),
    ("atof", "atof parse_float compare_char parse_next parse_done parse_exponent"),
    ("ftoa", "ftoa"),
]
# what the compiler calls (src/fmath.c)
ENTRIES = "fneg fabs fadd fsuby fmul fdivy ftoi itof ftrunc ffloor fround atof ftoa".split()

LABEL = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*|[0-9]+\$):")
COND = {"z", "nz", "c", "nc", "p", "m", "pe", "po"}


def split(line):
    """(label, code, comment) of a source line; code without the label. In asz80 a character
    constant is a quote and one character ('0, ';), while a quote after a letter is a register
    name (af')."""
    i, n = 0, len(line)
    while i < n and line[i] != ";":
        if line[i] == "'" and not (i and line[i - 1].isalnum()):
            i += 2
        else:
            i += 1
    code, sep, comment = line[:i], line[i:i + 1], line[i + 1:]
    label = None
    m = LABEL.match(code)
    if m:
        label = m.group(1)
        code = code[m.end():]
    return label, code.strip(), (sep + comment) if sep else ""


def preprocess(lines):
    """Resolve .if/.else/.endif and expand macros; returns the kept lines and the constants."""
    consts, macros, out, stack = {}, {}, [], []
    i = 0

    def active():
        return all(stack)

    while i < len(lines):
        line = lines[i]
        label, code, comment = split(line)
        word = code.split()[0] if code else ""
        if re.match(r"^[A-Za-z_]\w*\s+\.equ\s", code):
            word = ".equ"
        if word == ".if":
            expr = code[3:].strip()
            stack.append(bool(eval(expr, {}, dict(consts))) if active() else False)
        elif word == ".else":
            outer = all(stack[:-1])
            stack[-1] = outer and not stack[-1]
        elif word == ".endif":
            stack.pop()
        elif not active():
            pass
        elif word == ".macro":
            name = code.split()[1]
            body = []
            i += 1
            while split(lines[i])[1].split()[:1] != [".endm"]:
                body.append(lines[i])
                i += 1
            macros[name] = body
        elif re.match(r"^[A-Za-z_]\w*\s*=", code) and not label:
            name, expr = code.split("=", 1)
            consts[name.strip()] = eval(expr.strip(), {}, dict(consts))
        elif re.match(r"^[A-Za-z_]\w*\s+\.equ\s", code) and not label:
            name, expr = re.match(r"^([A-Za-z_]\w*)\s+\.equ\s+(.*)$", code).groups()
            consts[name] = eval(expr, {}, dict(consts))
        elif word in macros:
            if label:
                out.append(label + ":")
            body = macros[word]
            for k, b in enumerate(body):
                bl, bc, bcm = split(b)
                note = bcm[1:].strip()
                if not k:
                    note = word + (": " + note if note else "")
                out.append("\t\t" + bc + ("\t; " + note if note else ""))
        else:
            out.append(line)
        i += 1
    if stack:
        sys.exit("fmath: unbalanced .if in mathr.asm")
    return out, consts


def translate(lines, consts):
    """[(routine, line)]: z88dk syntax with prefixed labels; routine = the global label the line belongs to
    (comment lines before a routine belong to it)."""
    globs = [split(l)[0] for l in lines if split(l)[0] and not split(l)[0].endswith("$")]
    gset = set(globs)
    out, cur, pending = [], None, []

    def ref(tok, scope):
        if re.fullmatch(r"[0-9]+\$", tok):
            return "%s%s_%s" % (PREFIX, scope, tok[:-1])
        if tok in gset:
            return PREFIX + tok
        if tok in consts:
            return str(consts[tok])
        return tok

    for line in lines:
        label, code, comment = split(line)
        if label and not label.endswith("$"):
            cur = label
        newlabel = ref(label, cur) + ":" if label else ""
        if code:
            parts = code.split(None, 1)
            op, args = parts[0], parts[1] if len(parts) > 1 else ""
            if op == ".dw":
                op = "defw"
            elif op == ".db":
                op = "defb"
            elif op.startswith("."):
                sys.exit("fmath: directive not handled: " + line)
            # character constants: '0 -> '0'
            args = re.sub(r"(?<![A-Za-z0-9])'(.)", lambda m: "'%s'" % m.group(1), args)
            # rename label and constant references in the operands
            args = re.sub(r"[0-9]+\$|[A-Za-z_][A-Za-z0-9_]*'?", lambda m: ref(m.group(0), cur), args)
            text = "        %-8s%s" % (op, args)
            note = comment[1:].strip()
            if note:
                text = "%-40s; %s" % (text, note)
            text = (newlabel + "\n" if newlabel else "") + text.rstrip()
        else:
            text = newlabel + ("  " + comment if comment else "") if newlabel else comment.rstrip()
        if not label and not code:
            pending.append(text)            # comments and blank lines go with the next code line
        else:
            out.extend((cur, p) for p in pending)
            pending = []
            out.append((cur, text))
    out.extend((cur, p) for p in pending)
    return out, globs


def last_instruction(lines):
    for l in reversed(lines):
        code = l.split(";")[0].strip()
        code = re.sub(r"^\S+:", "", code).strip()
        if code:
            return code
    return ""


def unconditional(ins):
    w = ins.replace(",", " ").split()
    if not w:
        return False
    if w[0] in ("ret", "reti", "retn") and len(w) == 1:
        return True
    if w[0] in ("jp", "jr") and len(w) == 2:
        return True
    if w[0] == "defw":            # a table
        return True
    return False


def modules():
    lines = open(SRC).read().split("\n")
    kept, consts = preprocess(lines)
    body_start = next(i for i, l in enumerate(kept) if split(l)[0] == "fneg") - 0
    # the comment block before fneg starts at the previous ;---- line
    while body_start > 0 and not kept[body_start - 1].startswith(";---"):
        body_start -= 1
    while body_start > 0 and kept[body_start - 1].startswith(";"):
        body_start -= 1
    tr, globs = translate(kept[body_start:], consts)
    owner = {}
    for name, routines in MODULES:
        for r in routines.split():
            owner[r] = name
    missing = [g for g in globs if g not in owner]
    if missing:
        sys.exit("fmath: routines not in MODULES: " + " ".join(missing))
    text = {name: [] for name, _ in MODULES}
    order = []
    for routine, l in tr:
        m = owner[routine]
        if not order or order[-1] != m:
            if m in order:
                sys.exit("fmath: module %s is not contiguous in mathr.asm" % m)
            order.append(m)
        text[m].append(l)
    for a, b in zip(order, order[1:]):
        ins = last_instruction(text[a])
        if not unconditional(ins):
            sys.exit("fmath: module %s falls through into %s (last instruction: %s)" % (a, b, ins))
    defined = {m: {PREFIX + r for r in rs.split()} for m, rs in MODULES}
    files = {}
    for m, _ in MODULES:
        body = "\n".join(text[m]).strip("\n")
        # the linker may place the modules anywhere: a relative jump to another module becomes
        # the same absolute jump (1 byte more, same flags)
        labels = set(re.findall(r"^(" + PREFIX + r"[A-Za-z0-9_]+):", body, re.M))

        def far(mt):
            if mt.group(3) in labels:
                return mt.group(0)
            if mt.group(1) == "djnz":
                sys.exit("fmath: djnz to another module: " + mt.group(0))
            return mt.group(0).replace(mt.group(1), "jp", 1).replace(" ; ", " ; jr in mathr.asm: ", 1) \
                if " ; " in mt.group(0) else mt.group(0).replace(mt.group(1), "jp", 1) + "  ; jr in mathr.asm"
        body = re.sub(r"^        (jr|djnz)(\s+(?:[a-z]+,)?)(" + PREFIX + r"[A-Za-z0-9_]+)\b.*$", far, body, flags=re.M)
        refs = set(re.findall(r"\b" + PREFIX + r"[A-Za-z0-9_]+", body))
        labels = set(re.findall(r"^(" + PREFIX + r"[A-Za-z0-9_]+):", body, re.M))
        needs = sorted(r for r in refs - labels if not any(r in defined[o] for o in [m]))
        head = (";! provides: %s\n;! needs: %s\n"
                "; Floating point (%s): from Forth850 v1.4's mathr.asm, (c) 2022 Robert van Engelen,\n"
                "; BSD 3-Clause (rt/z80/ext/forth850/). Generated by tools/fmath.py: do not edit.\n"
                "; IEEE 754 single precision in BCDE (B = sign and exponent); BCDE' is the second\n"
                "; operand. Uses AF, BC, DE, HL and their shadow copies; keeps IX and IY.\n\n"
                % (" ".join(sorted(defined[m])), " ".join(needs), m))
        files["fmath_%s.asm" % m] = head + body + "\n"
    return files, order


def assemble(files, order):
    sys.path.insert(0, os.path.join(FORTH, "tests"))
    import machine
    tmp = tempfile.mkdtemp()
    asm = os.path.join(tmp, "fmath.asm")
    with open(asm, "w") as f:
        f.write("        org     %04Xh\n" % ORG)
        for m in order:
            f.write(files["fmath_%s.asm" % m])
    lst = os.path.join(tmp, "fmath.lst")
    r = subprocess.run([machine.PKFORTH, "--target", "z80", asm, "-o", os.path.join(tmp, "fmath.bin"), "-l", lst],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit("fmath: assembly failed:\n" + r.stdout + r.stderr)
    code = open(os.path.join(tmp, "fmath.bin"), "rb").read()
    addr = {}
    for line in open(lst):          # ADDRESS  BYTES  LINE  label: ...
        m = re.match(r"^([0-9A-F]{6})  .{24}\s*\d+  ([A-Za-z_]\w*):", line)
        if m:
            addr[m.group(2)] = int(m.group(1), 16)
    out = ["/* fmath_code.c - Forth850's floating-point library (rt/z80/fmath_*.asm, from",
           " * rt/z80/ext/forth850/mathr.asm, (c) 2022 Robert van Engelen, BSD 3-Clause), assembled",
           " * at %04Xh for the compiler's Z80 emulator (fmath.c). Generated by tools/fmath.py: do not edit. */" % ORG,
           '#include "fmath.h"', "",
           "const unsigned fmath_org = 0x%04X;" % ORG,
           "const unsigned fmath_size = %d;" % len(code),
           "const unsigned char fmath_code[] = {"]
    for i in range(0, len(code), 16):
        out.append("    " + " ".join("0x%02X," % b for b in code[i:i + 16]))
    out.append("};")
    out.append("const FmathEntry fmath_entries[] = {")
    for e in ENTRIES:
        out.append('    { "%s", 0x%04X },' % (e, addr[PREFIX + e]))
    out.append("    { 0, 0 }")
    out.append("};")
    return "\n".join(out) + "\n"


def main():
    check = "--check" in sys.argv
    files, order = modules()
    files_c = assemble(files, order)
    want = {os.path.join(RT, n): t for n, t in files.items()}
    want[CODE_C] = files_c
    stale = [p for p, t in want.items() if not os.path.exists(p) or open(p).read() != t]
    if check:
        for p in stale:
            print("fmath: %s is not up to date: run python3 pkforth/tools/fmath.py" % os.path.relpath(p, FORTH))
        if not stale:
            print("ok    the floating-point runtime is what tools/fmath.py makes from mathr.asm")
        return 1 if stale else 0
    for p in stale:
        open(p, "w", newline="\n").write(want[p])
        print("fmath: wrote " + os.path.relpath(p, FORTH))
    return 0


if __name__ == "__main__":
    sys.exit(main())
