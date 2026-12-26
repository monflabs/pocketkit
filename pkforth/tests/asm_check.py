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
- Each processor: errors that must stay errors.
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

TMP = tempfile.mkdtemp(prefix="pkasm")
failed = 0


def report(ok, what, detail=""):
    global failed
    print("%s  %s" % ("ok  " if ok else "FAIL", what))
    if not ok:
        failed += 1
        if detail:
            print("      " + detail.strip().replace("\n", "\n      "))


def pk(target, asm_text, name):
    """assemble with pkforth: (bytes or None, messages)"""
    asm = os.path.join(TMP, name + ".asm")
    binf = os.path.join(TMP, name + ".bin")
    with open(asm, "w") as f:
        f.write(asm_text)
    if os.path.exists(binf):
        os.remove(binf)
    r = subprocess.run([machine.PKFORTH, "--target", target, asm, "-o", binf], capture_output=True, text=True)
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
    ("lh5801", "        .org $FFFF\n        .word 1\n", "too large"),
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


check_z80()
check_golden()
print("asm_check: %s" % ("all passed" if not failed else "%d FAILED" % failed))
sys.exit(1 if failed else 0)
