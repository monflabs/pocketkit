#!/usr/bin/env python3
"""Check pkforth's assembler (src/asm/).

    python3 pkforth/tests/asm_check.py

- The Z80 and the eZ80: every instruction form, and pkforth's programs (the test files) for
  --target z80, g850, ez80 and ti84ce, give the bytes of z88dk-z80asm, the reference (skipped
  when z88dk is not installed). For z88dk, the eZ80's DW24 is written DEFP, its name there.
- The 68000 and the LH5801: instructions whose bytes were checked against Motorola's and
  MAME's encodings, and against pkforth's earlier assemblers on every test program.
- The 6502: its 151 opcodes, each in its one mode, as Ghidra's description of the 6502 encodes
  them, and the assembler's choices (zero page or absolute, long branches).
- The 6809: its instructions, each in all its modes, as Ghidra's description of the 6809 encodes
  them, every indexed form, and the assembler's choices (direct page or extended, the size of an
  offset, long branches).
- The 8086 family: every instruction form gives the bytes of clang's assembler, the reference
  (skipped when clang is not installed); then the assembler's choices, sections and long
  jumps.
- The HD61700: every instruction form (hd61700_forms.txt), as the assembler HD61 encodes it, and
  the assembler's choices (long jumps, names known later).
- Each processor: errors that must stay errors.
- Every target: a .bin written directly is the .bin of the .asm (the test files).
"""
import glob, os, re, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

TMP = tempfile.mkdtemp(prefix="pkasm")
failed = 0
DIRECT = ["z80", "g850", "ez80", "ti84ce", "m68k", "ti92p", "lh5801", "pc1500", "6502", "c64", "6809", "8086", "dos", "fx890p", "z1gr",
          "hd61700", "fx870p", "vx4"]


def report(ok, what, detail=""):
    global failed
    print("%s  %s" % ("ok  " if ok else "FAIL", what))
    if not ok:
        failed += 1
        if detail:
            print("      " + detail.strip().replace("\n", "\n      "))


def pk(target, asm_text, name, options=()):
    """assemble with pkforth: (bytes or None, messages)"""
    asm = os.path.join(TMP, name + ".asm")
    binf = os.path.join(TMP, name + ".bin")
    with open(asm, "w") as f:
        f.write(asm_text)
    if os.path.exists(binf):
        os.remove(binf)
    r = subprocess.run([machine.PKFORTH, "--target", target, *options, asm, "-o", binf], capture_output=True, text=True)
    return (open(binf, "rb").read() if r.returncode == 0 else None), r.stdout + r.stderr


def z88dk(asm_text, name, ez):
    asm = os.path.join(TMP, name + "_z88dk.asm")
    with open(asm, "w") as f:
        f.write(re.sub(r"\bdw24\b", "defp", asm_text, flags=re.I))
    try:
        binf = machine.assemble(asm, cpu="ez80" if ez else None)
    except RuntimeError as e:
        return None, str(e)
    return open(binf, "rb").read(), ""


def first_difference(a, b):
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            return i
    return min(len(a), len(b))


def z80_forms(ez):
    """every instruction form of the Z80 (ez: and of the eZ80 in ADL mode)"""
    R8 = ["b","c","d","e","h","l","(hl)","a"]
    IDX = ["(ix+5)","(iy-3)","(ix)"]
    HALF = ["ixh","ixl","iyh","iyl"]
    RP = ["bc","de","hl","sp"]
    L = []
    for d in R8:
        for s in R8:
            if d == s == "(hl)" or (ez and d == s and d in "bcde"): continue
            L.append("ld %s,%s" % (d, s))
        L.append("ld %s,12h" % d)
    for x in IDX:
        for r in R8:
            if r == "(hl)": continue
            L += ["ld %s,%s" % (r, x), "ld %s,%s" % (x, r)]
        L.append("ld %s,0AAh" % x)
    for h in HALF:
        for r in ["b","c","d","e","a"] + [k for k in HALF if k[:2] == h[:2]]:
            L += ["ld %s,%s" % (h, r), "ld %s,%s" % (r, h)]
        L.append("ld %s,7" % h)
    L += ["ld a,(bc)","ld a,(de)","ld a,(1234h)","ld (bc),a","ld (de),a","ld (1234h),a","ld a,i","ld a,r","ld i,a","ld r,a"]
    for p in RP + ["ix","iy"]:
        L += ["ld %s,1234h" % p, "ld %s,(1234h)" % p, "ld (1234h),%s" % p]
    L += ["ld sp,hl","ld sp,ix","ld sp,iy"]
    for op in ["add","adc","sub","sbc","and","xor","or","cp"]:
        for r in R8 + IDX + HALF:
            L += ["%s a,%s" % (op, r), "%s %s" % (op, r)]
        L += ["%s a,33h" % op, "%s 33h" % op]
    for p in RP:
        L += ["add hl,%s" % p, "adc hl,%s" % p, "sbc hl,%s" % p]
    for x in ["ix","iy"]:
        for p in ["bc","de",x,"sp"]:
            L.append("add %s,%s" % (x, p))
    for op in ["inc","dec"]:
        for r in R8 + IDX + HALF + RP + ["ix","iy"]:
            L.append("%s %s" % (op, r))
    for p in ["bc","de","hl","af","ix","iy"]:
        L += ["push " + p, "pop " + p]
    L += ["ex de,hl","ex af,af'","ex (sp),hl","ex (sp),ix","ex (sp),iy"]
    for op in ["rlc","rrc","rl","rr","sla","sra","srl"]:
        for r in R8 + IDX:
            L.append("%s %s" % (op, r))
    for op in ["bit","res","set"]:
        for n in range(8):
            for r in R8 + IDX:
                L.append("%s %d,%s" % (op, n, r))
    L += ["jp 1234h","jp (hl)","jp (ix)","jp (iy)","call 1234h","ret","djnz $","jr $+5","jr $-7"]
    for c in ["nz","z","nc","c","po","pe","p","m"]:
        L += ["jp %s,1234h" % c, "call %s,1234h" % c, "ret %s" % c]
    for c in ["nz","z","nc","c"]:
        L.append("jr %s,$+10" % c)
    L += ["rst %d" % n for n in range(0, 64, 8)] + ["im 0","im 1","im 2"]
    L += ["in a,(12h)","out (12h),a","in (c)"] + ["in %s,(c)" % r for r in "bcdehla"] + ["out (c),%s" % r for r in "bcdehla"] + ["out (c),0"]
    L += "nop rlca rrca rla rra daa cpl scf ccf halt exx di ei neg retn reti rrd rld ldi cpi ini outi ldd cpd ind outd ldir cpir inir otir lddr cpdr indr otdr".split()
    if ez:
        RR = ["bc","de","hl","ix","iy"]
        for rr in RR:
            for m in ["(hl)","(ix+5)","(iy-3)"]:
                L += ["ld %s,%s" % (rr, m), "ld %s,%s" % (m, rr)]
            for x in ["ix+5","iy-3"]:
                L.append("lea %s,%s" % (rr, x))
        L += ["pea ix+5","pea iy-3"] + ["mlt " + p for p in RP]
        L += ["tst a,%s" % r for r in R8] + ["tst a,33h"]
        L += ["in0 %s,(12h)" % r for r in "bcdehla"] + ["out0 (12h),%s" % r for r in "bcdehla"]
        L += ["ld mb,a","ld a,mb","slp","stmix","rsmix"]
        L = [l for l in L if l not in ("out (c),0",)]
    return L


def check_z80():
    try:
        machine.z88dk_env()
    except RuntimeError as e:
        print("skip  Z80 and eZ80 against z88dk: " + str(e))
        return
    for ez in (False, True):
        L = z80_forms(ez)
        text = "\n".join((["        .assume adl=1"] if ez else []) + ["        org 0"] + ["        " + l for l in L]) + "\n"
        cpu = "ez80" if ez else "z80"
        mine, msg = pk(cpu, text, cpu + "_forms")
        ref, rmsg = z88dk(text, cpu + "_forms", ez)
        detail = msg or rmsg
        if mine is not None and ref is not None and mine != ref:
            detail = "first difference at %Xh" % first_difference(mine, ref)
        report(mine is not None and mine == ref, "%s: %d instruction forms, as z88dk assembles them" % (cpu, len(L)), detail)
    for target, ez in (("z80", False), ("g850", False), ("ez80", True), ("ti84ce", True)):
        same, total, bad = 0, 0, []
        for f in sorted(os.listdir(HERE)):
            if not f.endswith(".fs") or "_err" in f:
                continue
            asm = os.path.join(TMP, "%s_%s.asm" % (target, f[:-3]))
            r = subprocess.run([machine.PKFORTH, "--target", target, os.path.join(HERE, f), "-o", asm],
                               capture_output=True, text=True)
            if r.returncode:
                continue                # a program for other machines
            total += 1
            text = open(asm).read()
            mine, msg = pk(target, text, "%s_%s_pk" % (target, f[:-3]))
            ref, rmsg = z88dk(text, "%s_%s" % (target, f[:-3]), ez)
            if mine is not None and mine == ref:
                same += 1
            else:
                bad.append("%s: %s" % (f, (msg or rmsg or "first difference at %Xh" % first_difference(mine, ref)).strip()[:200]))
        report(not bad and total > 0, "%s: %d programs, as z88dk assembles them" % (target, total), "\n".join(bad[:5]))


# (target, source, the bytes): checked against the processor's encodings
# The NMOS 6502's 151 opcodes, mnemonic/mode/opcode, as Ghidra 12.2's SLEIGH description of the
# 6502 (Processors/6502/data/languages/6502.slaspec) encodes them (STA # left out: no such
# instruction), the same as MOS's programming manual
M6502_OPCODES = (
    "ADC/abs/6D ADC/abx/7D ADC/aby/79 ADC/imm/69 ADC/izx/61 ADC/izy/71 ADC/zp/65 ADC/zpx/75 "
    "AND/abs/2D AND/abx/3D AND/aby/39 AND/imm/29 AND/izx/21 AND/izy/31 AND/zp/25 AND/zpx/35 "
    "ASL/abs/0E ASL/abx/1E ASL/acc/0A ASL/zp/06 ASL/zpx/16 BCC/rel/90 BCS/rel/B0 BEQ/rel/F0 "
    "BIT/abs/2C BIT/zp/24 BMI/rel/30 BNE/rel/D0 BPL/rel/10 BRK/imp/00 BVC/rel/50 BVS/rel/70 "
    "CLC/imp/18 CLD/imp/D8 CLI/imp/58 CLV/imp/B8 CMP/abs/CD CMP/abx/DD CMP/aby/D9 CMP/imm/C9 "
    "CMP/izx/C1 CMP/izy/D1 CMP/zp/C5 CMP/zpx/D5 CPX/abs/EC CPX/imm/E0 CPX/zp/E4 CPY/abs/CC "
    "CPY/imm/C0 CPY/zp/C4 DEC/abs/CE DEC/abx/DE DEC/zp/C6 DEC/zpx/D6 DEX/imp/CA DEY/imp/88 "
    "EOR/abs/4D EOR/abx/5D EOR/aby/59 EOR/imm/49 EOR/izx/41 EOR/izy/51 EOR/zp/45 EOR/zpx/55 "
    "INC/abs/EE INC/abx/FE INC/zp/E6 INC/zpx/F6 INX/imp/E8 INY/imp/C8 JMP/abs/4C JMP/ind/6C "
    "JSR/abs/20 LDA/abs/AD LDA/abx/BD LDA/aby/B9 LDA/imm/A9 LDA/izx/A1 LDA/izy/B1 LDA/zp/A5 "
    "LDA/zpx/B5 LDX/abs/AE LDX/aby/BE LDX/imm/A2 LDX/zp/A6 LDX/zpy/B6 LDY/abs/AC LDY/abx/BC "
    "LDY/imm/A0 LDY/zp/A4 LDY/zpx/B4 LSR/abs/4E LSR/abx/5E LSR/acc/4A LSR/zp/46 LSR/zpx/56 "
    "NOP/imp/EA ORA/abs/0D ORA/abx/1D ORA/aby/19 ORA/imm/09 ORA/izx/01 ORA/izy/11 ORA/zp/05 "
    "ORA/zpx/15 PHA/imp/48 PHP/imp/08 PLA/imp/68 PLP/imp/28 ROL/abs/2E ROL/abx/3E ROL/acc/2A "
    "ROL/zp/26 ROL/zpx/36 ROR/abs/6E ROR/abx/7E ROR/acc/6A ROR/zp/66 ROR/zpx/76 RTI/imp/40 "
    "RTS/imp/60 SBC/abs/ED SBC/abx/FD SBC/aby/F9 SBC/imm/E9 SBC/izx/E1 SBC/izy/F1 SBC/zp/E5 "
    "SBC/zpx/F5 SEC/imp/38 SED/imp/F8 SEI/imp/78 STA/abs/8D STA/abx/9D STA/aby/99 STA/izx/81 "
    "STA/izy/91 STA/zp/85 STA/zpx/95 STX/abs/8E STX/zp/86 STX/zpy/96 STY/abs/8C STY/zp/84 "
    "STY/zpx/94 TAX/imp/AA TAY/imp/A8 TSX/imp/BA TXA/imp/8A TXS/imp/9A TYA/imp/98"
).split()

# each mode: an operand, and the bytes after the opcode
M6502_MODES = {"imp": ("", ""), "acc": ("a", ""), "imm": ("#$12", "12"), "zp": ("$34", "34"), "zpx": ("$34,x", "34"),
               "zpy": ("$34,y", "34"), "abs": ("$1234", "3412"), "abx": ("$1234,x", "3412"), "aby": ("$1234,y", "3412"),
               "ind": ("($1234)", "3412"), "izx": ("($34,x)", "34"), "izy": ("($34),y", "34"), "rel": ("$+2", "00")}


def m6502_forms():
    """every opcode once: the source, and its bytes"""
    src, hexes = "        .org    $0200\n", []
    for f in M6502_OPCODES:
        mn, mode, op = f.split("/")
        operand, tail = M6502_MODES[mode]
        src += "        %-7s %s\n" % (mn.lower(), operand)
        hexes.append(op + tail)
    return src, " ".join(hexes)


# The 6809's instructions, mnemonic/operands/opcodes, as Ghidra 12.2's SLEIGH description of the 6809
# (Processors/MC6800/data/languages/6x09*.sinc) encodes them, the same as Motorola's programming
# manual: inh none, m1 and m2 a byte or a cell at an address of any mode or (first opcode, 8x or Cx)
# immediate, mj the address of a jump, ea an indexed one, rel and rel2 a branch, reg registers
M6809_OPCODES = (
    "NEGA/inh/40 NEGB/inh/50 NEG/m1/00,60,70 COMA/inh/43 COMB/inh/53 COM/m1/03,63,73 LSRA/inh/44 "
    "LSRB/inh/54 LSR/m1/04,64,74 RORA/inh/46 RORB/inh/56 ROR/m1/06,66,76 ASRA/inh/47 ASRB/inh/57 "
    "ASR/m1/07,67,77 LSLA/inh/48 LSLB/inh/58 LSL/m1/08,68,78 ROLA/inh/49 ROLB/inh/59 ROL/m1/09,69,79 "
    "DECA/inh/4A DECB/inh/5A DEC/m1/0A,6A,7A INCA/inh/4C INCB/inh/5C INC/m1/0C,6C,7C TSTA/inh/4D "
    "TSTB/inh/5D TST/m1/0D,6D,7D JMP/mj/0E,6E,7E CLRA/inh/4F CLRB/inh/5F CLR/m1/0F,6F,7F NOP/inh/12 "
    "SYNC/inh/13 LBRA/rel2/16 LBSR/rel2/17 DAA/inh/19 ORCC/imm1/1A ANDCC/imm1/1C SEX/inh/1D "
    "BRA/rel/20 BRN/rel/21 BHI/rel/22 BLS/rel/23 BCC/rel/24 BCS/rel/25 BNE/rel/26 BEQ/rel/27 "
    "BVC/rel/28 BVS/rel/29 BPL/rel/2A BMI/rel/2B BGE/rel/2C BLT/rel/2D BGT/rel/2E BLE/rel/2F "
    "LEAX/ea/30 LEAY/ea/31 LEAS/ea/32 LEAU/ea/33 RTS/inh/39 ABX/inh/3A RTI/inh/3B CWAI/imm1/3C "
    "MUL/inh/3D SWI/inh/3F SUBA/m1/80,90,A0,B0 SUBB/m1/C0,D0,E0,F0 CMPA/m1/81,91,A1,B1 "
    "CMPB/m1/C1,D1,E1,F1 SBCA/m1/82,92,A2,B2 SBCB/m1/C2,D2,E2,F2 SUBD/m2/83,93,A3,B3 "
    "ADDD/m2/C3,D3,E3,F3 ANDA/m1/84,94,A4,B4 ANDB/m1/C4,D4,E4,F4 BITA/m1/85,95,A5,B5 "
    "BITB/m1/C5,D5,E5,F5 LDA/m1/86,96,A6,B6 LDB/m1/C6,D6,E6,F6 STA/m1/97,A7,B7 STB/m1/D7,E7,F7 "
    "EORA/m1/88,98,A8,B8 EORB/m1/C8,D8,E8,F8 ADCA/m1/89,99,A9,B9 ADCB/m1/C9,D9,E9,F9 "
    "ORA/m1/8A,9A,AA,BA ORB/m1/CA,DA,EA,FA ADDA/m1/8B,9B,AB,BB ADDB/m1/CB,DB,EB,FB "
    "CMPX/m2/8C,9C,AC,BC LDD/m2/CC,DC,EC,FC BSR/rel/8D JSR/mj/9D,AD,BD STD/m2/DD,ED,FD "
    "LDX/m2/8E,9E,AE,BE LDU/m2/CE,DE,EE,FE STX/m2/9F,AF,BF STU/m2/DF,EF,FF LBRN/rel2/1021 "
    "LBHI/rel2/1022 LBLS/rel2/1023 LBCC/rel2/1024 LBCS/rel2/1025 LBNE/rel2/1026 LBEQ/rel2/1027 "
    "LBVC/rel2/1028 LBVS/rel2/1029 LBPL/rel2/102A LBMI/rel2/102B LBGE/rel2/102C LBLT/rel2/102D "
    "LBGT/rel2/102E LBLE/rel2/102F SWI2/inh/103F CMPD/m2/1083,1093,10A3,10B3 "
    "CMPY/m2/108C,109C,10AC,10BC LDY/m2/108E,109E,10AE,10BE STY/m2/109F,10AF,10BF "
    "LDS/m2/10CE,10DE,10EE,10FE STS/m2/10DF,10EF,10FF SWI3/inh/113F CMPU/m2/1183,1193,11A3,11B3 "
    "CMPS/m2/118C,119C,11AC,11BC PSHS/reg/34 PSHU/reg/36 PULS/reg/35 PULU/reg/37 EXG/reg/1E "
    "TFR/reg/1F"
).split()

# an operand of each mode, and its bytes, by the opcode's high digit; the forms of an index
M6809_MODES = {"8": "imm", "C": "imm", "0": "dir", "9": "dir", "D": "dir", "1": "dir", "6": "idx", "A": "idx", "E": "idx", "7": "ext", "B": "ext", "F": "ext"}
M6809_INDEXED = [(",%s", "84"), ("5,%s", "05"), ("-16,%s", "10"), ("15,%s", "0F"), ("16,%s", "8810"), ("-17,%s", "88EF"), ("127,%s", "887F"),
                 ("-128,%s", "8880"), ("128,%s", "890080"), ("-129,%s", "89FF7F"), ("$1234,%s", "891234"), (",%s+", "80"), (",%s++", "81"),
                 (",-%s", "82"), (",--%s", "83"), ("b,%s", "85"), ("a,%s", "86"), ("d,%s", "8B"), ("<5,%s", "8805"), (">5,%s", "890005"),
                 ("[,%s]", "94"), ("[5,%s]", "9805"), ("[-129,%s]", "99FF7F"), ("[,%s++]", "91"), ("[,--%s]", "93"), ("[b,%s]", "95"),
                 ("[a,%s]", "96"), ("[d,%s]", "9B")]


def m6809_forms():
    """every opcode once, then every indexed form with each register: the source, and its bytes"""
    src, hexes = "        org     $0200\n", []

    def add(mn, operand, code):
        nonlocal src
        src += "        %-7s %s\n" % (mn.lower(), operand)
        hexes.append(code)
    for f in M6809_OPCODES:
        mn, kind, ops = f.split("/")
        for op in ops.split(","):
            if kind == "inh": add(mn, "", op)
            elif kind == "imm1": add(mn, "#$12", op + "12")
            elif kind == "ea": add(mn, "5,y", op + "25")
            elif kind == "rel": add(mn, "*+2", op + "00")
            elif kind == "rel2": add(mn, "*+%d" % (len(op) // 2 + 2), op + "0000")
            elif kind == "reg": add(mn, "a,b" if mn in ("TFR", "EXG") else "a,b,x", op + ("89" if mn in ("TFR", "EXG") else "16"))
            else:
                mode = M6809_MODES[op[-2]]
                if mode == "imm": add(mn, "#$12" if kind == "m1" else "#$1234", op + ("12" if kind == "m1" else "1234"))
                else: add(mn, {"dir": "$34", "idx": "5,y", "ext": "$1234"}[mode], op + {"dir": "34", "idx": "25", "ext": "1234"}[mode])
    for r, bits in ("x", 0), ("y", 0x20), ("u", 0x40), ("s", 0x60):
        for form, code in M6809_INDEXED:
            add("lda", form % r, "A6%02X%s" % (int(code[:2], 16) | bits, code[2:]))
    add("ldd", "[$1234]", "EC9F1234")
    n = sum(len(h) // 2 for h in hexes)                     # to the program counter: 8 and 16 bits
    add("leax", "$%X,pcr" % (0x200 + n + 3 + 4), "308C04")
    add("leax", "$%X,pcr" % (0x200 + n + 3), "308CFD")
    add("leax", "$%X,pcr" % (0x200 + n + 6 + 4 + 200), "308D00C8")
    n += 10
    add("ldd", "[$%X,pcr]" % (0x200 + n + 3 + 4), "EC9C04")
    add("ldd", "[$%X,pcr]" % (0x200 + n + 3 + 4 + 200), "EC9D00C8")
    for r, bit in ("cc", 1), ("a", 2), ("b", 4), ("d", 6), ("dp", 8), ("x", 0x10), ("y", 0x20), ("u", 0x40), ("pc", 0x80):
        add("pshs", r, "34%02X" % bit)
        if r != "u": add("pulu", r, "37%02X" % bit)
    add("pshu", "s,d,x", "3656")
    for r, n in ("d", 0), ("x", 1), ("y", 2), ("u", 3), ("s", 4), ("pc", 5):
        add("tfr", r + ",x", "1F%X1" % n)
        add("exg", "d," + r, "1E0%X" % n)
    for r, n in ("a", 8), ("b", 9), ("cc", 10), ("dp", 11): add("tfr", r + ",b", "1F%X9" % n)
    for a, b in ("asl", "08"), ("lsl", "08"): add(a, "$34", b + "34"); add(a + "a", "", "48")
    add("bhs", "*+2", "2400"); add("blo", "*+2", "2500"); add("lbhs", "*+4", "10240000"); add("lblo", "*+4", "10250000")
    return src, " ".join(hexes)


def i86_forms(l186):
    """every instruction form of the 8086, or those that the 80186 adds"""
    R16 = "ax cx dx bx sp bp si di".split()
    R8 = "al cl dl bl ah ch dh bh".split()
    SEG = "es ss ds".split()
    MEM = ["[bx+si]", "[bx+di]", "[bp+si]", "[bp+di]", "[si]", "[di]", "[bx]", "[1234h]", "[bp]", "[si+5]", "[bx-3]",
           "[bp+di+127]", "[bx+si+128]", "[bp-129]", "[es:di]", "[cs:bx+1234h]", "[ss:bp+si-1]"]
    L = []
    if l186:
        L += ["push 5", "push -1", "push 1234h", "push 80h"]
        for r in R16:
            L += ["imul %s,%s,5" % (r, x) for x in R16 + ["[bx+4]"]] + ["imul %s,bx,1000" % r, "imul %s,-3" % r]
        for op in "rol ror rcl rcr shl shr sar".split():
            L += ["%s %s,4" % (op, x) for x in R16 + R8 + ["byte [bx]", "word [es:di+2]"]]
        L += ["enter 16,0", "enter 300,2", "leave", "pusha", "popa", "bound ax,[bx]", "insb", "insw", "outsb", "outsw", "rep outsw"]
        return L
    for op in "add or adc sbb and sub xor cmp mov test".split():
        for regs, size, imms in ((R16, "word", ("5", "-5", "1234h", "0FFF0h")), (R8, "byte", ("5", "0F0h"))):
            for r in regs:
                L += ["%s %s,%s" % (op, r, x) for x in regs]
                L += ["%s %s,%s" % (op, r, n) for n in imms]
            for m in MEM:
                L += ["%s %s,%s" % (op, m, regs[3])] + ["%s %s %s,%s" % (op, size, "%s" % m, n) for n in imms]
                L += ["%s %s,%s" % (op, r, m) for r in (regs[0], regs[6])] if op != "test" else []
                L += ["%s %s,%s" % (op, m, regs[0])]
    for op in "inc dec not neg mul imul div idiv".split():
        L += ["%s %s" % (op, x) for x in R16 + R8 + ["%s %s" % (z, m) for z in ("byte", "word") for m in MEM]]
    for op in "rol ror rcl rcr shl shr sar".split():
        for n in ("1", "cl"):
            L += ["%s %s,%s" % (op, x, n) for x in R16 + R8 + ["%s %s" % (z, m) for z in ("byte", "word") for m in MEM]]
    for op in ("push", "pop"):
        L += ["%s %s" % (op, x) for x in R16 + SEG + ["word " + m for m in MEM]]
    L += ["push cs"]
    for g in SEG:
        L += ["mov %s,%s" % (g, x) for x in R16 + MEM] + ["mov %s,%s" % (x, g) for x in R16 + MEM]
    L += ["xchg ax,%s" % r for r in R16[1:]] + ["xchg %s,%s" % (m, r) for m in MEM for r in ("bx", "cl")]
    for op in ("lea", "lds", "les"):
        L += ["%s %s,%s" % (op, r, m) for r in R16 for m in MEM if m[1:4] not in ("es:", "cs:", "ss:")]
    L += ["call ax", "call word [bx+2]", "call far [bx+2]", "jmp si", "jmp word [1234h]", "jmp far [di]"]
    L += ["ret", "ret 4", "retf", "retf 6", "int 21h", "int3", "into", "iret", "aam", "aad", "xlatb",
          "in al,12h", "in ax,12h", "in al,dx", "in ax,dx", "out 12h,al", "out 12h,ax", "out dx,al", "out dx,ax"]
    L += "aaa aas cbw clc cld cli cmc cmpsb cmpsw cwd daa das hlt lahf lodsb lodsw movsb movsw nop popf pushf sahf scasb scasw stc std sti stosb stosw wait".split()
    L += ["rep movsw", "rep stosb", "repe cmpsb", "repne scasb", "lock inc word [bx]"]
    L += ["%s $+5" % j for j in "jo jno jb jae je jne jbe ja js jns jp jnp jl jge jle jg jcxz loop loope loopne".split()]
    L += ["jmp $+5", "jmp $-100", "jmp $+1234h", "call $+100", "jmp 1234h:5678h", "call 1234h:5678h"]
    return L


labels = 0
ATT = {     # Intel syntax gives these their 32-bit form, in 16-bit code too: written in AT&T's
    "call far [bx+2]": "lcallw *2(%bx)", "jmp far [di]": "ljmpw *(%di)", "ret": "retw", "ret 4": "retw $4",
    "retf": "lretw", "retf 6": "lretw $6", "call $+100": "CALL: callw CALL+100"}


def to_clang(line):
    """an instruction as clang's Intel syntax writes it"""
    if line in ATT:
        return ".att_syntax\n%s\n.intel_syntax noprefix" % ATT[line]
    line = re.sub(r"\b([0-9][0-9A-Fa-f]*)h\b", lambda m: str(int(m[1], 16)), line)
    line = re.sub(r"\[(\w\w):", r"\1:[", line)                 # [es:di] is es:[di]
    line = re.sub(r"\b(byte|word)(?=\s+(\w\w:)?\[)", r"\1 ptr", line)
    line = re.sub(r"\bfar\s+(?=\[)", "dword ptr ", line)
    line = re.sub(r"^(\s*)(call|jmp)(\s+)(\d+):(\d+)", r"\1l\2\3\4, \5", line)
    if "$" in line:
        global labels
        labels += 1
        line = "L%d: %s" % (labels, line.replace("$", "L%d" % labels))
    return line


def clang86(text, name):
    """clang's bytes for a list of instructions: (bytes or None, messages)"""
    src, obj = os.path.join(TMP, name + ".s"), os.path.join(TMP, name + ".o")
    with open(src, "w") as f:
        f.write(".code16\n.intel_syntax noprefix\n" + text)
    r = subprocess.run(["clang", "-target", "i386-unknown-linux-code16", "-c", src, "-o", obj], capture_output=True, text=True)
    if r.returncode:
        return None, r.stderr
    d = open(obj, "rb").read()          # an ELF file: its section .text
    shoff, = struct.unpack_from("<I", d, 32)
    size, count, names = struct.unpack_from("<HHH", d, 46)
    sec = [struct.unpack_from("<10I", d, shoff + i * size) for i in range(count)]
    for x in sec:
        at = sec[names][4] + x[0]
        if d[at:d.index(b"\0", at)] == b".text":
            return d[x[4]:x[4] + x[5]], ""
    return None, "no .text"


def check_i86():
    if not shutil.which("clang"):
        print("skip  8086 against clang: clang is not installed")
        return
    for l186 in (False, True):
        L = i86_forms(l186)
        what = "80186" if l186 else "8086"
        opts = ["--cpu", "80186"] if l186 else []
        text = "        org 0\n" + "".join("        %s\n" % l for l in L)
        mine, msg = pk("8086", text, "i86_forms", opts)
        ref, rmsg = clang86("".join(to_clang(l) + "\n" for l in L), "i86_forms")
        detail = msg or rmsg
        if mine is not None and ref is not None and mine != ref:    # the instructions that differ
            bad = []
            for l in L:
                a, b = pk("8086", "        org 0\n        %s\n" % l, "one", opts)[0], clang86(to_clang(l) + "\n", "one")[0]
                if a != b:
                    bad.append("%s: %s, clang %s" % (l, a and a.hex(), b and b.hex()))
                if len(bad) == 20:
                    break
            detail = "\n".join(bad)
        report(mine is not None and mine == ref, "%s: %d instruction forms, as clang assembles them" % (what, len(L)), detail)
        if not l186:
            continue
        refused = [l for l in L if pk("8086", "        org 0\n        %s\n" % l, "one")[0] is None]
        report(len(refused) == len(L), "8086: refuses the %d forms that the 80186 adds" % len(L),
               "accepts " + "; ".join(l for l in L if l not in refused)[:300])


def check_hd61700():
    """tests/hd61700_forms.txt: bytes and instruction, where NEXT is the address after it"""
    with open(os.path.join(HERE, "hd61700_forms.txt")) as f:
        forms = [l.rstrip("\n").split("  ", 1) for l in f if l.strip() and l[0] != "#"]
    text, want, at = ["        ORG     0\n"], b"", 0
    for n, (hexes, ins) in enumerate(forms):
        text.append("        ORG     %d\n        %s\nn%d:\n" % (at, ins.replace("NEXT", "n%d" % n), n))
        want += bytes.fromhex(hexes)
        at = len(want)
    mine, msg = pk("hd61700", "".join(text), "hd61700_forms")
    if mine is not None and mine != want:
        msg = "first difference at %Xh" % first_difference(mine, want)
    report(mine == want, "HD61700: %d instruction forms, as HD61 assembles them" % len(forms), msg)


GOLDEN = [
    ("m68k", """        org     0
        move.l  d0,-(a6)
        move.l  (a6)+,d1
        move.l  8(a6),d0
        move.w  d0,($FF01).w
        move.b  d0,(a0,d1.w)
        lea     lab(pc),a0
        movem.l d0-d2/a0,-(sp)
        movem.l (sp)+,d0-d2/a0
        addq.l  #4,a6
        moveq   #-1,d0
        cmp.l   #100000,d1
        bne     lab
        bra.w   lab
        dbra    d0,lab
        jsr     lab
        lsl.l   #2,d0
        asr.l   d1,d0
        muls.w  d1,d0
        divu.w  #10,d0
        ext.l   d0
        swap    d0
        link    a5,#-8
        unlk    a5
        rts
lab:    dc.l    lab
        dc.b    "AB",0
        even
""", "2D00 221E 202E0008 31C0FF01 11801000 41FA003A 48E7E080 4CDF0107 588E 70FF B2BC000186A0 6624 60000022"
     " 51C8001E 4EB90000004C E588 E2A0 C1C1 80FC000A 48C0 4840 4E55FFF8 4E5D 4E75 0000004C 414200 00"),
    ("lh5801", """        .msfirst
        .org    $0100
        LDI     A,$12
        LDI     YH,lab >> 8
        LDI     YL,lab & $FF
        LDA     (U)
        STA     #($F001)
        INC     U
        DEC     X
        ADC     YL
        SBC     (Y)
        PSH     Y
        POP     X
        SJP     lab
        JMP     lab
        BZS     lab
        BZR     $+2
        LOP     UL,$-1
        RTN
        VEJ     (C0)
lab:    .word   lab
        .byte   1,2,"AB"
        .block  3
""", "B512 5801 5A21 25 FDAEF001 64 46 12 11 FD98 FD0A BE0121 BA0121 8B06 8900 8803 9A C0 0121 01024142 000000"),
    # a branch past 255 bytes: the opposite branch over a JMP
    ("lh5801", """        .org    0
        BZS     far
        .block  300
far:    RTN
""", "8903 BA0131" + " 00" * 300 + " 9A"),
    # BCH, always taken: a JMP
    ("lh5801", """        .org    0
        BCH     far
        .block  300
far:    RTN
""", "BA012F" + " 00" * 300 + " 9A"),
    ("6502", *m6502_forms()),
    # LDA has no zero page,Y: absolute,Y; a name defined after its use: absolute; branches
    # back; a branch past 127 bytes: the opposite branch over a JMP; the data directives
    ("6502", """        .org    $0800
        lda     $12,y
        ldx     $12,y
        lda     later
back:   bne     back
        bcc     back
        beq     far
        .block  200
far:    rts
later:  .equ    $12
        .word   far, $1234
        .byte   1, "AB", later >> 4
        .text   "C"
""", "B91200 B612 AD1200 D0FE 90FC D003 4CD908" + " 00" * 200 + " 60 D9083412 01414201 43"),
    ("6809", *m6809_forms()),
    # an address in the direct page known before its use: direct, else extended; SETDP; branches
    # back; branches past 127 bytes: the long branch, JMP and JSR; the data directives
    ("6809", """        org     $0800
zw      equ     $10
        ldd     zw
        std     zw+1
        lda     later
        lda     <later
        lda     >zw
back:   bne     back
        bsr     back
        beq     far
        bra     far
        bsr     far
        setdp   $12
        ldb     $1234
        ldb     $34
        rmb     200
far:    rts
later   equ     $12
        fdb     far,$1234
        fcb     1,later*2,255
        fcc     "A,b"
""", "DC10 DD11 B60012 9612 B60010 26FE 8DFC 102700D3 7E08E7 BD08E7 D634 F60034" + " 00" * 200 + " 39 08E71234 0124FF 412C62"),
    # sections: the data after the code, on its own addresses (the small model) or following
    ("8086", """        org     100h
        mov     bx,var
        mov     ax,[tab+2]
        section .data align=16 vstart=16
var:    dw      5, code_end
tab:    db      "AB", 0
        section .text
code_end:
        ret
        section .data
        resb    2
        dw      tab
""", "BB1000 A11600 C3" + " 00" * 9 + " 0500 0601 414200 0000 1400"),
    # a branch past 127 bytes: the opposite branch over a JMP; a jump back; a name known
    # only later takes the long forms
    ("8086", """        org     0
        je      away
        jmp     away
        add     bx,later
        mov     al,[bx+later]
        resb    200
away:   jmp     away
        jmp     near $+3
        ret
later   equ     5
""", "7503E9D300 E9D000 81C30500 8A870500" + " 00" * 200 + " EBFE E90000 C3"),
    # a jump past 127 bytes: JP, and the jump at the end of an operation a JP after it; back;
    # a name known only later
    ("hd61700", """        ORG     0
        JR      Z,far
        JR      far
        LD      $2,5,JR far
back:   JR      NZ,back
        LD      $3,later
        DS      200
far:    RTN
later   EQU     7
""", "30D900 37D900 420205 37D900 B481 420307" + " 00" * 200 + " F7"),
]

# (target, source, a part of the message)
ERRORS = [
    ("z80", "        org 0\n        jr far\n        defs 200\nfar:    ret\n", "out of range"),
    ("z80", "        org 0\n        ld (hl),(hl)\n", "bad operands"),
    ("z80", "        org 0\n        ld a,300\n", "out of range"),
    ("z80", "        org 0\n        lea ix,ix+2\n", "unknown instruction"),
    ("ez80", "        .assume adl=1\n        org 0\n        ld b,b\n", "mode prefix"),
    ("ez80", "        .assume adl=0\n", "ADL=1"),
    ("z80", "        org 0\nx:      nop\nx:      nop\n", "twice"),
    ("z80", "        org 0\n        jp nowhere\n", "undefined"),
    ("m68k", "        org 0\n        nop\n        dc.b 1\n        nop\n", "odd address"),
    ("m68k", "        org 0\n        moveq #300,d0\n", "out of range"),
    ("m68k", "        org 0\n        bra.s next\nnext:   rts\n", "next instruction"),
    ("lh5801", "        .org 0\n        LDI A,256\n", "out of range"),
    ("6502", "        .org 0\n        lda #256\n", "out of range"),
    ("6502", "        .org 0\n        sta #1\n", "immediate"),
    ("6502", "        .org 0\n        sty $1234,x\n", "zero-page address"),
    ("6502", "        .org 0\n        stx $12,x\n", "does not take"),
    ("6502", "        .org 0\n        lda ($1234),y\n", "out of range"),
    ("6502", "        .org 0\n        ror ($12),y\n", "does not take"),
    ("6502", "        .org 0\n        inx $12\n", "does not take"),
    ("6502", "        .org 0\n        jmp nowhere\n", "undefined"),
    ("6809", "        org 0\n        lda #256\n", "out of range"),
    ("6809", "        org 0\n        sta #1\n", "immediate"),
    ("6809", "        org 0\n        leax $1234\n", "indexed operand"),
    ("6809", "        org 0\n        lda [,x+]\n", "counts by 2"),
    ("6809", "        org 0\n        lda 5,x+\n", "no offset"),
    ("6809", "        org 0\n        lda 5,z\n", "bad index"),
    ("6809", "        org 0\n        lda <200,x\n", "out of range"),
    ("6809", "        org 0\n        lda <$1234\n", "direct page"),
    ("6809", "        org 0\n        tfr a,x\n", "one size"),
    ("6809", "        org 0\n        pshs s\n", "does not take"),
    ("6809", "        org 0\n        pulu x,u\n", "does not take"),
    ("6809", "        org 0\n        rts 1\n", "takes no operand"),
    ("6809", "        org 0\n        jsr nowhere\n", "undefined"),
    ("6809", "        org 0\n        ldx a\n", "undefined"),
    ("6809", "        org $FFFF\n        fdb 1\n", "too large"),
    ("lh5801", "        .org $FFFF\n        .word 1\n", "too large"),
    ("8086", "        org 0\n        mov [bx],5\n", "byte or word"),
    ("8086", "        org 0\n        mov ax,bl\n", "different sizes"),
    ("8086", "        org 0\n        mov ax,[cx]\n", "not an address"),
    ("8086", "        org 0\n        mov al,300\n", "out of range"),
    ("8086", "        org 0\n        mov cs,ax\n", "bad operands"),
    ("8086", "        org 0\n        loop away\n        resb 200\naway:    ret\n", "out of range"),
    ("8086", "        org 0\n        jmp short away\n        resb 200\naway:    ret\n", "out of range"),
    ("8086", "        org 0\n        shl ax,3\n", "80186"),
    ("8086", "        org 0\n        in al,300h\n", "port"),
    ("8086", "        org 0\n        jmp nowhere\n", "undefined"),
    ("hd61700", "        ORG 0\n        JP nowhere\n", "undefined"),
    ("hd61700", "        ORG 0\n        LD $32,1\n", "register"),
    ("hd61700", "        ORG 0\n        LD $2,256\n", "out of range"),
    ("hd61700", "        ORG 0\n        LDM $0,($2),9\n", "does not take these operands"),
    ("hd61700", "        ORG 0\n        MOV $2,$3\n", "unknown instruction"),
    ("hd61700", "        ORG 0\n        STW $6,(IX+2)\n", "does not take"),
    # never cut short: an operand, a name or a label past 255 characters, more than 64 items
    ("z80", "        org 0\n        defb 1+" + "1+" * 130 + "1\n", "operand is too long"),
    ("z80", "        org 0\n        defb " + ",".join(["1"] * 65) + "\n", "too many items"),
    ("z80", "        org 0\n" + "x" * 256 + ": nop\n", "label is too long"),
    ("m68k", "        org 0\nk       equ     " + "y" * 256 + "\n", "name is too long"),
    ("lh5801", "        .org 0\n        LDI A," + "(" * 130 + "1" + ")" * 130 + "\n", "operand is too long"),
]

# (target, source, the bytes): long text that must assemble whole
LONG = [
    ("z80", "        org 0\n        nop                     ; " + "c" * 5000 + "\n        defb 2", "0002"),
    ("z80", "        org 0\n" + "n" * 255 + ": defb 3\n        defw " + "n" * 255 + "\n", "030000"),
    ("z80", "        org 0\n        defb " + ",".join(["4"] * 64) + "\n", "04" * 64),
]


def check_golden():
    for target, src, hexes in GOLDEN + LONG:
        want = bytes.fromhex(hexes.replace(" ", ""))
        mine, msg = pk(target, src, "golden")
        detail = msg
        if mine is not None and mine != want:
            detail = "first difference at %Xh" % first_difference(mine, want)
        report(mine == want, "%s: %d bytes of known encodings" % (target, len(want)), detail)
    for target, src, part in ERRORS:
        mine, msg = pk(target, src, "error")
        report(mine is None and part in msg, "%s: refuses %s" % (target, src.strip().splitlines()[-1].strip()[:60]),
               msg or "assembled")


def check_direct():
    """a .bin written from the Forth source is the .bin of the .asm written from it"""
    def one(job):
        target, src = job
        base = os.path.join(TMP, target + "-" + os.path.basename(src)[:-3])
        run = lambda i, o: subprocess.run([machine.PKFORTH, "--target", target, i, "-o", o], capture_output=True).returncode
        if run(src, base + ".asm"):
            return None                 # a compile-error test, or not for this target
        if run(src, base + "1.bin") or run(base + ".asm", base + "2.bin"):
            return src
        with open(base + "1.bin", "rb") as a, open(base + "2.bin", "rb") as b:
            return "" if a.read() == b.read() else src
    sources = sorted(glob.glob(os.path.join(HERE, "*.fs")))
    for target in DIRECT:
        with ThreadPoolExecutor(4) as pool:
            r = [x for x in pool.map(one, [(target, s) for s in sources]) if x is not None]
        report(not any(r), "%s: %d programs, the same .bin directly and from their .asm" % (target, len(r)),
               ", ".join(os.path.basename(x) for x in r if x))


check_z80()
check_i86()
check_hd61700()
check_golden()
check_direct()
print("asm_check: %s" % ("all passed" if not failed else "%d FAILED" % failed))
sys.exit(1 if failed else 0)
