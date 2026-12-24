#!/usr/bin/env python3
"""asm68k: a small 68000 assembler for pkforth's output (--target m68k, ti92p), in Motorola
syntax. Python 3 only.

    python3 pkforth/tools/asm68k.py prog.asm [-o prog.bin] [--reloc prog.rel] [-l prog.lst]

It writes a flat binary from the lowest address assembled to the highest. --reloc also
writes the offsets, from the start of the binary, of each 32-bit field that holds the
address of a label (a loader that moves the program adds the distance to each one): one
hexadecimal offset per line.

The language:
  label:                       a label (a name, then a colon), alone or before a statement
  name equ EXPR, name = EXPR   a constant
  org EXPR                     where the next byte goes (the first org: the start)
  dc.b, dc.w, dc.l ITEMS       data; dc.b also takes "strings"
  ds.b, ds.w, ds.l COUNT       COUNT zero bytes, words or longs
  even, align N                pad with zeros to a multiple of 2, or of N
  ; comment                    also a line starting with *
Numbers: 123, $7F, 7Fh (starting with a digit), %1010, 'c'. Expressions: + - * / & | ^ << >>
~, unary -, and parentheses; a label in an expression is an address.

Instructions: the 68000's, with the sizes .b .w .l (word when none is given) and every
addressing mode: Dn, An (SP is A7), (An), (An)+, -(An), d(An), d(An,Xn.w|.l), ADDR.w,
ADDR.l or ADDR (long), d(PC), d(PC,Xn), #EXPR. A branch without a size (bra, bne...) is
short when its target is close enough, else word. Unsupported: the 68010+ instructions,
MOVEP, ABCD/SBCD/NBCD, CHK, TAS, RESET, MOVE USP.
"""
import re, sys

SIZES = {"b": 0, "w": 1, "l": 2}
CC = {"t": 0, "ra": 0, "f": 1, "hi": 2, "ls": 3, "cc": 4, "hs": 4, "cs": 5, "lo": 5, "ne": 6, "eq": 7,
      "vc": 8, "vs": 9, "pl": 10, "mi": 11, "ge": 12, "lt": 13, "gt": 14, "le": 15}


class AsmError(Exception):
    pass


# ---------------------------------------------------------------- expressions

class Val:
    """A value: n, plus rel labels' addresses (rel = 0: a constant, 1: an address)."""
    def __init__(self, n, rel=0, known=True):
        self.n, self.rel, self.known = n, rel, known


TOKEN = re.compile(r"\s*(?:(\$[0-9A-Fa-f]+|%[01]+|[0-9][0-9A-Fa-f]*[hH]\b|\d+)|('(?:[^'\\]|\\.)')|([A-Za-z_]\w*)|(<<|>>|[-+*/&|^~()]))")


def tokens(s):
    out, i = [], 0
    s = s.strip()
    while i < len(s):
        m = TOKEN.match(s, i)
        if not m or m.end() == i:
            raise AsmError("bad expression: " + s)
        num, ch, name, op = m.groups()
        if num:
            if num[0] == "$":
                out.append(("n", int(num[1:], 16)))
            elif num[0] == "%":
                out.append(("n", int(num[1:], 2)))
            elif num[-1] in "hH":
                out.append(("n", int(num[:-1], 16)))
            else:
                out.append(("n", int(num)))
        elif ch:
            c = ch[1:-1]
            out.append(("n", ord(c[1]) if c[0] == "\\" else ord(c)))
        elif name:
            out.append(("s", name))
        else:
            out.append(("o", op))
        i = m.end()
    return out


class Expr:
    PREC = [("|",), ("^",), ("&",), ("<<", ">>"), ("+", "-"), ("*", "/")]

    def __init__(self, asm, text):
        self.asm, self.t, self.i = asm, tokens(text), 0
        if not self.t:
            raise AsmError("missing expression")

    def peek(self):
        return self.t[self.i] if self.i < len(self.t) else (None, None)

    def value(self):
        v = self.binary(0)
        if self.i != len(self.t):
            raise AsmError("bad expression")
        return v

    def binary(self, level):
        if level == len(self.PREC):
            return self.unary()
        a = self.binary(level + 1)
        while self.peek()[0] == "o" and self.peek()[1] in self.PREC[level]:
            op = self.t[self.i][1]
            self.i += 1
            b = self.binary(level + 1)
            a = self.apply(op, a, b)
        return a

    def apply(self, op, a, b):
        known = a.known and b.known
        if op == "+":
            return Val(a.n + b.n, a.rel + b.rel, known)
        if op == "-":
            return Val(a.n - b.n, a.rel - b.rel, known)
        if (a.rel or b.rel) and known:
            raise AsmError("an address can only be added or subtracted")
        if op == "*":
            return Val(a.n * b.n, 0, known)
        if op == "/":
            if known and b.n == 0:
                raise AsmError("division by zero")
            return Val(int(a.n / b.n) if known else 0, 0, known)
        n = {"&": lambda: a.n & b.n, "|": lambda: a.n | b.n, "^": lambda: a.n ^ b.n,
             "<<": lambda: a.n << b.n, ">>": lambda: a.n >> b.n}[op]() if known else 0
        return Val(n, 0, known)

    def unary(self):
        k, v = self.peek()
        if k == "o" and v in ("-", "~", "+"):
            self.i += 1
            a = self.unary()
            if a.rel and v != "+":
                raise AsmError("an address cannot be negated")
            return Val(-a.n if v == "-" else ~a.n if v == "~" else a.n, a.rel, a.known)
        if k == "o" and v == "(":
            self.i += 1
            a = self.binary(0)
            if self.peek() != ("o", ")"):
                raise AsmError("missing )")
            self.i += 1
            return a
        if k == "n":
            self.i += 1
            return Val(v)
        if k == "s":
            self.i += 1
            return self.asm.symbol(v)
        raise AsmError("bad expression")


# ---------------------------------------------------------------- operands

REG = re.compile(r"^(?:([dD][0-7])|([aA][0-7])|([sS][pP]))$")


def reg(s):
    """('d', n) or ('a', n) or None"""
    m = REG.match(s.strip())
    if not m:
        return None
    if m.group(3):
        return ("a", 7)
    r = m.group(1) or m.group(2)
    return (r[0].lower(), int(r[1]))


def split_operands(s):
    """Split at commas outside parentheses and quotes."""
    out, depth, cur, q = [], 0, "", None
    for c in s:
        if q:
            cur += c
            if c == q:
                q = None
        elif c in "\"'":
            q = c
            cur += c
        elif c == "(":
            depth += 1
            cur += c
        elif c == ")":
            depth -= 1
            cur += c
        elif c == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += c
    if cur.strip() or out:
        out.append(cur.strip())
    return out


class Op:
    """An operand: kind in dn an ind postinc predec disp index absw absl pcdisp pcindex imm
    sr ccr reglist."""
    def __init__(self, kind, r=0, expr=None, xreg=None, xlong=False, mask=0):
        self.kind, self.r, self.expr, self.xreg, self.xlong, self.mask = kind, r, expr, xreg, xlong, mask


def reglist(s):
    """the mask (bit 0 = d0 ... bit 15 = a7) of 'd0-d3/a0/a6', or None"""
    mask = 0
    for part in s.split("/"):
        rr = part.split("-")
        if len(rr) > 2:
            return None
        a, b = reg(rr[0]), reg(rr[-1])
        if not a or not b:
            return None
        i, j = (a[1] + (8 if a[0] == "a" else 0)), (b[1] + (8 if b[0] == "a" else 0))
        if j < i:
            return None
        for k in range(i, j + 1):
            mask |= 1 << k
    return mask


def parse_op(s):
    s = s.strip()
    lo = s.lower()
    if lo == "sr":
        return Op("sr")
    if lo == "ccr":
        return Op("ccr")
    r = reg(s)
    if r:
        return Op("dn" if r[0] == "d" else "an", r[1])
    if s.startswith("#"):
        return Op("imm", expr=s[1:])
    if "/" in s or re.match(r"^[dDaA][0-7]-[dDaA][0-7]$", s):
        m = reglist(s)
        if m is not None:
            return Op("reglist", mask=m)
    m = re.match(r"^-\(\s*(\w+)\s*\)$", s)
    if m and reg(m.group(1)) and reg(m.group(1))[0] == "a":
        return Op("predec", reg(m.group(1))[1])
    m = re.match(r"^\(\s*(\w+)\s*\)(\+?)$", s)
    if m and reg(m.group(1)) and reg(m.group(1))[0] == "a":
        return Op("postinc" if m.group(2) else "ind", reg(m.group(1))[1])
    m = re.match(r"^(.*)\(\s*(\w+)\s*(?:,\s*(\w+)(?:\.([wWlL]))?\s*)?\)$", s)
    if m and (reg(m.group(2)) or m.group(2).lower() == "pc"):
        disp = m.group(1).strip() or "0"
        base = m.group(2).lower()
        if m.group(3):
            x = reg(m.group(3))
            if not x:
                raise AsmError("bad index register: " + s)
            xl = (m.group(4) or "w").lower() == "l"
            if base == "pc":
                return Op("pcindex", 0, disp, x, xl)
            if reg(base)[0] != "a":
                raise AsmError("bad base register: " + s)
            return Op("index", reg(base)[1], disp, x, xl)
        if base == "pc":
            return Op("pcdisp", 0, disp)
        if reg(base)[0] != "a":
            raise AsmError("bad base register: " + s)
        return Op("disp", reg(base)[1], disp)
    m = re.match(r"^(.+)\.([wWlL])$", s)            # names have no dots: X.w is an address
    if m:
        return Op("absw" if m.group(2).lower() == "w" else "absl", expr=m.group(1).strip())
    return Op("absl", expr=s)


# ---------------------------------------------------------------- the assembler

class Asm:
    def __init__(self):
        self.syms = {}            # name -> Val
        self.final = False

    def symbol(self, name):
        if name in self.syms:
            return self.syms[name]
        if self.final:
            raise AsmError("undefined symbol: " + name)
        return Val(0, 0, False)

    def eval(self, text):
        return Expr(self, text).value()

    # -- output of one statement

    def word(self, w):
        self.out.extend(((w >> 8) & 0xFF, w & 0xFF))

    def long_(self, v):
        """a 32-bit field; an address is recorded for --reloc"""
        if v.rel not in (0, 1) and v.known:
            raise AsmError("not an address or a number")
        if v.rel == 1:
            self.relocs.append(self.pc + len(self.out))
        n = v.n & 0xFFFFFFFF
        self.out.extend(((n >> 24) & 0xFF, (n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF))

    def num(self, text, lo, hi, what="value"):
        v = self.eval(text)
        if v.known and v.rel:
            raise AsmError("%s cannot be an address here" % what)
        if v.known and not lo <= v.n <= hi:
            raise AsmError("%s out of range: %d" % (what, v.n))
        return v.n if v.known else 0

    def ea(self, op, size, data_ok=True):
        """(mode<<3|reg, extension writer) of an operand"""
        k = op.kind
        if k == "dn":
            return 0 << 3 | op.r, None
        if k == "an":
            return 1 << 3 | op.r, None
        if k == "ind":
            return 2 << 3 | op.r, None
        if k == "postinc":
            return 3 << 3 | op.r, None
        if k == "predec":
            return 4 << 3 | op.r, None
        if k == "disp":
            return 5 << 3 | op.r, lambda: self.word(self.num(op.expr, -32768, 32767, "displacement") & 0xFFFF)
        if k == "index":
            return 6 << 3 | op.r, lambda: self.brief(op, self.num(op.expr, -128, 127, "displacement"))
        if k == "absw":
            return 7 << 3 | 0, lambda: self.word(self.num(op.expr, -32768, 65535, "address") & 0xFFFF)
        if k == "absl":
            return 7 << 3 | 1, lambda: self.long_(self.eval(op.expr))
        if k == "pcdisp":
            return 7 << 3 | 2, lambda: self.word(self.pcrel(op.expr, 16) & 0xFFFF)
        if k == "pcindex":
            return 7 << 3 | 3, lambda: self.brief(op, self.pcrel(op.expr, 8))
        if k == "imm":
            if size == 2:
                return 7 << 3 | 4, lambda: self.long_(self.eval(op.expr))
            if size == 1:
                return 7 << 3 | 4, lambda: self.word(self.num(op.expr, -32768, 65535, "immediate") & 0xFFFF)
            return 7 << 3 | 4, lambda: self.word(self.num(op.expr, -128, 255, "immediate") & 0xFF)
        raise AsmError("bad operand")

    def brief(self, op, disp):
        x = op.xreg
        self.word((1 if x[0] == "a" else 0) << 15 | x[1] << 12 | (1 if op.xlong else 0) << 11 | (disp & 0xFF))

    def pcrel(self, text, bits):
        """a PC-relative displacement from the extension word now being written"""
        v = self.eval(text)
        if not v.known:
            return 0
        if v.rel != 1:
            raise AsmError("a PC-relative operand needs an address")
        d = v.n - (self.pc + len(self.out))
        lim = 1 << (bits - 1)
        if not -lim <= d < lim:
            if not self.final:
                return 0
            raise AsmError("PC-relative displacement out of range: %d" % d)
        return d

    def emit(self, opword, *eas):
        self.word(opword)
        for e in eas:
            if e:
                e()

    # -- the instructions

    def insn(self, mn, size_s, ops):
        sz = SIZES[size_s] if size_s else None
        S = 1 if sz is None else sz          # Motorola's default size: word
        n = len(ops)
        o = [parse_op(x) for x in ops]

        def need(k):
            if n != k:
                raise AsmError("%s takes %d operand%s" % (mn, k, "s" if k != 1 else ""))

        def size_bits(s=S):   # 00 b, 01 w, 10 l
            return s << 6

        if mn in ("nop", "rts", "rte", "rtr", "illegal", "trapv"):
            need(0)
            return self.word({"nop": 0x4E71, "rts": 0x4E75, "rte": 0x4E73, "rtr": 0x4E77, "illegal": 0x4AFC, "trapv": 0x4E76}[mn])
        if mn == "stop":
            need(1)
            return self.emit(0x4E72, lambda: self.word(self.num(o[0].expr, 0, 65535)))
        if mn == "trap":
            need(1)
            return self.word(0x4E40 | self.num(o[0].expr, 0, 15, "vector"))
        if mn == "moveq":
            need(2)
            if o[0].kind != "imm" or o[1].kind != "dn":
                raise AsmError("moveq #n,Dn")
            return self.word(0x7000 | o[1].r << 9 | (self.num(o[0].expr, -128, 255) & 0xFF))
        if mn in ("move", "movea"):
            need(2)
            if o[1].kind == "ccr":
                m, e = self.ea(o[0], 1)
                return self.emit(0x44C0 | m, e)
            if o[1].kind == "sr":
                m, e = self.ea(o[0], 1)
                return self.emit(0x46C0 | m, e)
            if o[0].kind == "sr":
                m, e = self.ea(o[1], 1)
                return self.emit(0x40C0 | m, e)
            if o[1].kind == "an" and S == 0:
                raise AsmError("move.b to an address register")
            ms, es = self.ea(o[0], S)
            md, ed = self.ea(o[1], S)
            if (md >> 3) == 7 and (md & 7) >= 2:
                raise AsmError("bad destination")
            code = {0: 1, 1: 3, 2: 2}[S]
            return self.emit(code << 12 | (md & 7) << 9 | (md >> 3) << 6 | ms, es, ed)
        if mn in ("lea", "pea"):
            if mn == "lea":
                need(2)
                if o[1].kind != "an":
                    raise AsmError("lea <ea>,An")
                m, e = self.ea(o[0], 2)
                return self.emit(0x41C0 | o[1].r << 9 | m, e)
            need(1)
            m, e = self.ea(o[0], 2)
            return self.emit(0x4840 | m, e)
        if mn in ("clr", "neg", "negx", "not", "tst"):
            need(1)
            m, e = self.ea(o[0], S)
            base = {"clr": 0x4200, "neg": 0x4400, "negx": 0x4000, "not": 0x4600, "tst": 0x4A00}[mn]
            return self.emit(base | size_bits() | m, e)
        if mn == "ext":
            need(1)
            if o[0].kind != "dn" or S == 0:
                raise AsmError("ext.w or ext.l Dn")
            return self.word(0x4800 | (0x80 if S == 1 else 0xC0) | o[0].r)
        if mn == "swap":
            need(1)
            return self.word(0x4840 | o[0].r)
        if mn == "exg":
            need(2)
            a, b = o
            if a.kind == "dn" and b.kind == "dn":
                return self.word(0xC140 | a.r << 9 | b.r)
            if a.kind == "an" and b.kind == "an":
                return self.word(0xC148 | a.r << 9 | b.r)
            if a.kind == "an":
                a, b = b, a
            return self.word(0xC188 | a.r << 9 | b.r)
        if mn in ("link", "unlk"):
            if mn == "unlk":
                need(1)
                return self.word(0x4E58 | o[0].r)
            need(2)
            return self.emit(0x4E50 | o[0].r, lambda: self.word(self.num(o[1].expr, -32768, 32767) & 0xFFFF))
        if mn in ("jmp", "jsr"):
            need(1)
            m, e = self.ea(o[0], 2)
            return self.emit((0x4EC0 if mn == "jmp" else 0x4E80) | m, e)
        if mn in ("addq", "subq"):
            need(2)
            d = self.num(o[0].expr, 1, 8, "quick value")
            m, e = self.ea(o[1], S)
            return self.emit(0x5000 | (d & 7) << 9 | (0x100 if mn == "subq" else 0) | size_bits() | m, e)
        if mn in ("addx", "subx"):
            need(2)
            rm = 8 if o[0].kind == "predec" else 0
            return self.word((0xD100 if mn == "addx" else 0x9100) | o[1].r << 9 | size_bits() | rm | o[0].r)
        if mn == "cmpm":
            need(2)
            return self.word(0xB108 | o[1].r << 9 | size_bits() | o[0].r)
        if mn in ("adda", "suba", "cmpa") or (mn in ("add", "sub", "cmp") and n == 2 and o[1].kind == "an"):
            need(2)
            if S == 0:
                raise AsmError("%s.b to an address register" % mn)
            m, e = self.ea(o[0], S)
            base = {"add": 0xD000, "sub": 0x9000, "cmp": 0xB000}[mn.rstrip("a") if mn.endswith("a") else mn]
            return self.emit(base | o[1].r << 9 | (0x1C0 if S == 2 else 0xC0) | m, e)
        if mn in ("addi", "subi", "andi", "ori", "eori", "cmpi") or (mn in ("add", "sub", "and", "or", "eor", "cmp") and n == 2 and o[0].kind == "imm" and o[1].kind != "dn") \
                or (mn in ("eor",) and n == 2 and o[0].kind == "imm"):
            need(2)
            base = {"or": 0x0000, "and": 0x0200, "sub": 0x0400, "add": 0x0600, "eor": 0x0A00, "cmp": 0x0C00}[mn.rstrip("i")]
            if o[1].kind in ("ccr", "sr") and mn.rstrip("i") in ("and", "or", "eor"):
                return self.emit(base | (0x3C if o[1].kind == "ccr" else 0x7C),
                                 lambda: self.word(self.num(o[0].expr, 0, 65535) & (0xFF if o[1].kind == "ccr" else 0xFFFF)))
            m, e = self.ea(o[1], S)
            _, ie = self.ea(o[0], S)
            return self.emit(base | size_bits() | m, ie, e)
        if mn in ("add", "sub", "and", "or", "cmp", "eor"):
            need(2)
            base = {"add": 0xD000, "sub": 0x9000, "and": 0xC000, "or": 0x8000, "cmp": 0xB000, "eor": 0xB100}[mn]
            if mn == "eor":
                if o[0].kind != "dn":
                    raise AsmError("eor Dn,<ea>")
                m, e = self.ea(o[1], S)
                return self.emit(base | o[0].r << 9 | size_bits() | m, e)
            if o[1].kind == "dn":
                if mn in ("and", "or") and o[0].kind == "an":
                    raise AsmError("%s with an address register" % mn)
                m, e = self.ea(o[0], S)
                return self.emit(base | o[1].r << 9 | size_bits() | m, e)
            if o[0].kind != "dn" or mn == "cmp":
                raise AsmError("%s <ea>,Dn or Dn,<ea>" % mn)
            m, e = self.ea(o[1], S)
            return self.emit(base | o[0].r << 9 | 0x100 | size_bits() | m, e)
        if mn in ("mulu", "muls", "divu", "divs"):
            need(2)
            m, e = self.ea(o[0], 1)
            base = {"mulu": 0xC0C0, "muls": 0xC1C0, "divu": 0x80C0, "divs": 0x81C0}[mn]
            return self.emit(base | o[1].r << 9 | m, e)
        if mn in ("asl", "asr", "lsl", "lsr", "roxl", "roxr", "rol", "ror"):
            t = {"as": 0, "ls": 1, "rox": 2, "ro": 3}[mn[:-1]]
            d = 1 if mn[-1] == "l" else 0
            if n == 1:                              # memory, by one, word
                m, e = self.ea(o[0], 1)
                return self.emit(0xE0C0 | t << 9 | d << 8 | m, e)
            need(2)
            if o[1].kind != "dn":
                raise AsmError("%s: the destination is a data register" % mn)
            if o[0].kind == "imm":
                c = self.num(o[0].expr, 1, 8, "shift count")
                return self.word(0xE000 | (c & 7) << 9 | d << 8 | size_bits() | t << 3 | o[1].r)
            return self.word(0xE000 | o[0].r << 9 | d << 8 | size_bits() | 0x20 | t << 3 | o[1].r)
        if mn in ("btst", "bchg", "bclr", "bset"):
            need(2)
            t = {"btst": 0, "bchg": 1, "bclr": 2, "bset": 3}[mn]
            m, e = self.ea(o[1], 0)
            if o[0].kind == "dn":
                return self.emit(0x0100 | o[0].r << 9 | t << 6 | m, e)
            return self.emit(0x0800 | t << 6 | m, lambda: self.word(self.num(o[0].expr, 0, 31, "bit number")), e)
        if mn == "movem":
            need(2)
            to_mem = o[0].kind in ("reglist", "dn", "an")
            rl, ea_op = (o[0], o[1]) if to_mem else (o[1], o[0])
            mask = rl.mask if rl.kind == "reglist" else 1 << (rl.r + (8 if rl.kind == "an" else 0))
            if to_mem and ea_op.kind == "predec":
                mask = int("{:016b}".format(mask)[::-1], 2)
            m, e = self.ea(ea_op, S)
            return self.emit(0x4880 | (0 if to_mem else 0x400) | (0x40 if S == 2 else 0) | m, lambda: self.word(mask), e)
        if mn.startswith("db") and mn[2:] in CC:
            need(2)
            return self.emit(0x50C8 | CC[mn[2:]] << 8 | o[0].r, lambda: self.word(self.branch_disp(o[1].expr, 16) & 0xFFFF))
        if mn.startswith("s") and mn[1:] in CC and mn not in ("sub",):
            need(1)
            m, e = self.ea(o[0], 0)
            return self.emit(0x50C0 | CC[mn[1:]] << 8 | m, e)
        raise AsmError("unknown instruction: " + mn)

    def branch_disp(self, text, bits, base_off=2):
        v = self.eval(text)
        if not v.known:
            return 0
        d = v.n - (self.pc + base_off)
        lim = 1 << (bits - 1)
        if not -lim <= d < lim:
            if self.final:      # before, forward labels may still have the last pass's address
                raise AsmError("branch out of range: %d" % d)
            return 0
        return d

    # -- passes

    def statement(self, label, mn, args, line_no):
        """assemble one statement at self.pc into self.out"""
        mnl = mn.lower()
        base, _, size_s = mnl.partition(".")
        if size_s and size_s not in ("b", "w", "l", "s"):
            raise AsmError("bad size ." + size_s)
        if base in ("bra", "bsr") or (base.startswith("b") and base[1:] in CC and base not in ("bset", "bclr", "bchg", "btst")):
            cc = 0 if base == "bra" else 1 if base == "bsr" else CC[base[1:]]
            short = size_s in ("s", "b") or (size_s == "" and self.short.get(line_no))
            if short:
                d = self.branch_disp(args, 8)
                if self.final and (d == 0 or d == -1):
                    raise AsmError("a short branch cannot jump to the next instruction")
                self.word(0x6000 | cc << 8 | (d & 0xFF))
            else:
                self.word(0x6000 | cc << 8)
                self.word(self.branch_disp(args, 16) & 0xFFFF)
            return
        if base == "dbra":
            base = "dbf"
        self.insn(base, size_s if size_s != "s" else "", split_operands(args) if args.strip() else [])

    def parse(self, src):
        """lines -> [(line_no, label, mnemonic, args)]"""
        out = []
        for no, raw in enumerate(src.splitlines(), 1):
            line = strip_comment(raw)
            if not line.strip() or line.lstrip().startswith("*"):
                continue
            m = re.match(r"^\s*([A-Za-z_]\w*)\s*:\s*(.*)$", line)
            label, rest = (m.group(1), m.group(2)) if m else (None, line.strip())
            m = re.match(r"^([A-Za-z_]\w*)\s+(?:equ|EQU)\s+(.*)$", rest) or re.match(r"^([A-Za-z_]\w*)\s*=\s*(.*)$", rest)
            if m and not label:
                out.append((no, m.group(1), "equ", m.group(2)))
                continue
            m = re.match(r"^(\S+)\s*(.*)$", rest)
            out.append((no, label, m.group(1) if m else "", m.group(2) if m else ""))
        return out

    def run_pass(self, stmts):
        self.pc, self.chunks, self.relocs = None, [], []
        changed = False
        for no, label, mn, args in stmts:
            self.out = []
            try:
                lmn = mn.lower()
                if lmn == "equ":
                    v = self.eval(args)
                    old = self.syms.get(label)
                    self.syms[label] = v
                    changed |= old is None or old.n != v.n or old.known != v.known
                    continue
                if lmn == "org":
                    v = self.eval(args)
                    if not v.known:
                        raise AsmError("org needs a value known in advance")
                    self.pc = v.n
                    if label:
                        changed |= self.define(label)
                    continue
                if self.pc is None:
                    if not mn and not label:
                        continue
                    raise AsmError("no org before the first statement")
                if label:
                    changed |= self.define(label)
                if not mn:
                    continue
                if lmn in ("even", "align"):
                    a = 2 if lmn == "even" else self.num(args, 1, 1 << 16)
                    self.out.extend([0] * ((-self.pc) % a))
                elif lmn.startswith("dc."):
                    self.data(lmn[3:], args)
                elif lmn.startswith("ds."):
                    cnt = self.num(args, 0, 1 << 24, "count")
                    self.out.extend([0] * (cnt * {"b": 1, "w": 2, "l": 4}[lmn[3:]]))
                else:
                    if self.pc & 1:
                        raise AsmError("an instruction at an odd address (add 'even' before it)")
                    self.statement(label, mn, args, no)
            except AsmError as e:
                raise AsmError("line %d: %s" % (no, e))
            except (KeyError, IndexError, ValueError, AttributeError, TypeError):
                raise AsmError("line %d: cannot assemble: %s %s" % (no, mn, args))
            self.chunks.append((self.pc, self.out))
            self.pc += len(self.out)
        return changed

    def define(self, label):
        old = self.syms.get(label)
        if self.final and old is not None and old.n != self.pc:
            raise AsmError("label %s changed between passes" % label)
        if self.defined_now.get(label, False):
            raise AsmError("label defined twice: " + label)
        self.defined_now[label] = True
        self.syms[label] = Val(self.pc, 1)
        return old is None or old.n != self.pc

    def data(self, size, args):
        for item in split_operands(args):
            if item.startswith('"'):
                if size != "b" or not item.endswith('"') or len(item) < 2:
                    raise AsmError("bad string")
                self.out.extend(item[1:-1].encode("latin-1"))
                continue
            if size == "b":
                self.out.append(self.num(item, -128, 255) & 0xFF)
            elif size == "w":
                if self.pc & 1:
                    raise AsmError("dc.w at an odd address")
                self.word(self.num(item, -32768, 65535) & 0xFFFF)
            else:
                if self.pc & 1:
                    raise AsmError("dc.l at an odd address")
                self.long_(self.eval(item))

    def assemble(self, src):
        stmts = self.parse(src)
        self.short = {}
        # sizes: every unsized branch long first, then short where it fits, until nothing moves
        for _ in range(50):
            self.final = False
            self.defined_now = {}
            changed = self.run_pass(stmts)
            shrunk = self.pick_short(stmts)
            if not changed and not shrunk:
                break
        self.final = True
        self.defined_now = {}
        self.run_pass(stmts)
        if not self.chunks:
            return 0, b""
        lo = min(a for a, b in self.chunks)
        hi = max(a + len(b) for a, b in self.chunks)
        img = bytearray(hi - lo)
        for a, b in self.chunks:
            img[a - lo:a - lo + len(b)] = bytes(b)
        self.relocs = [r - lo for r in self.relocs]
        return lo, bytes(img)

    def pick_short(self, stmts):
        """mark the unsized branches whose target is now within a byte; True if any changed"""
        shrunk = False
        it = iter(self.chunks)                  # one chunk per statement that has a mnemonic
        for no, label, mn, args in stmts:
            lmn = mn.lower()
            if lmn in ("equ", "org", ""):
                continue
            try:
                a, b = next(it)
            except StopIteration:
                break
            base, _, size_s = lmn.partition(".")
            if size_s == "" and (base in ("bra", "bsr") or (base.startswith("b") and base[1:] in CC and base not in ("bset", "bclr", "bchg", "btst"))):
                if self.short.get(no):
                    continue
                v = self.eval(args)
                if v.known:
                    d = v.n - (a + 2)
                    if -128 <= d <= 127 and d not in (0, -1) and v.n != a + len(b):
                        # the target moves too when this one shrinks: keep a margin of 2
                        if -126 <= d <= 125:
                            self.short[no] = True
                            shrunk = True
        return shrunk


def strip_comment(line):
    out, q = "", None
    for c in line:
        if q:
            out += c
            if c == q:
                q = None
        elif c in "\"'":
            q = c
            out += c
        elif c == ";":
            break
        else:
            out += c
    return out.rstrip()


def main(argv):
    args = list(argv)
    out = rel = lst = None
    for flag in ("-o", "--reloc", "-l"):
        if flag in args:
            i = args.index(flag)
            v = args[i + 1]
            del args[i:i + 2]
            if flag == "-o":
                out = v
            elif flag == "--reloc":
                rel = v
            else:
                lst = v
    if len(args) != 1:
        sys.exit(__doc__)
    src = open(args[0], encoding="latin-1").read()
    a = Asm()
    try:
        lo, img = a.assemble(src)
    except AsmError as e:
        sys.exit("%s:%s" % (args[0], e))
    out = out or args[0].rsplit(".", 1)[0] + ".bin"
    open(out, "wb").write(img)
    if rel:
        open(rel, "w").write("".join("%X\n" % r for r in a.relocs))
    if lst:
        with open(lst, "w") as f:
            for name, v in sorted(a.syms.items(), key=lambda kv: kv[1].n):
                f.write("%08X %s\n" % (v.n & 0xFFFFFFFF, name))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
