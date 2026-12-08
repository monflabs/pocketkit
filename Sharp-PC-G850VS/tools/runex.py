#!/usr/bin/env python3
"""Assemble and run the developer-guide examples on rt850, then check their results.

    python3 tools/runex.py                 # run every examples/asm/*.asm
    python3 tools/runex.py exd_putstr -v    # one example, show its screen and registers

Each example is a z88dk-z80asm source assembled at 0100h and called at 0100h on a
snapshot with the machine-code area 0100-1FFF reserved (build/user.ram, made by
rt850/mkboot.sh). Directives in comments drive the test:

  ; @setup <rt850 command>   run before the call (e.g. "w 7F10 0000150000000000")
  ; @keys 09 91 28           key codes pressed one by one whenever the CPU waits in HALT;
                             code+80h = with SHIFT, 100 = ON/BREAK. Add "; @setup keybusy 100000"
                             to also deliver them to busy-polling code.
  Note: any comment of the form "; @word ..." is read as a directive.
  ; @timer                   let HALT wait for the 1 s timer (for timed routines)
  ; @snapshot booted         use build/booted.ram (no USER area) instead of user.ram
  ; @max N                   T-state budget (hex), default 4000000
  ; @jump                    start with rt850 "jump" (no return sentinel), for programs that
                             exit to BASIC and reset SP; combine with "@expect halt"
  ; @expect text R "TEXT"    screen row R (0-5), read back from LCD memory, equals TEXT (trailing spaces ignored)
  ; @expect text R C "TEXT"  the same from column C (the columns before hold graphics)
  ; @expect mem ADDR BYTES   memory at ADDR (hex) equals BYTES (hex)
  ; @expect reg R VAL        register a/b/c/d/e/h/l/bc/de/hl/ix/iy (hex) or flag cy/z (0/1)
  ; @expect pixel X Y V      LCD pixel (X 0-143, Y 0-47) is V (0/1)
  ; @expect out PORT         the program wrote to I/O port PORT at least once
  ; @expect beeps            the buzzer bits of port 18h were toggled on at least once
  ; @expect halt             the program is expected to stop in HALT (waiting for a key)
"""
import shutil, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RT = os.path.join(ROOT, "tools", "rt850", "rt850") + (".exe" if os.name == "nt" else "")
EXDIR = os.path.join(ROOT, "examples", "asm")
INCDIR = os.path.join(ROOT, "inc")
OUT = os.path.join(ROOT, "build", "examples")
Z88 = os.environ.get("Z88DK") or os.path.expanduser("~/tools/z88dk")


def z88dk():
    """(z88dk-z80asm command, environment): from $Z88DK or ~/tools/z88dk, else from the PATH."""
    env = dict(os.environ, ZCCCFG=os.path.join(Z88, "lib", "config"))
    env["PATH"] = os.path.join(Z88, "bin") + os.pathsep + os.environ.get("PATH", "")
    path = shutil.which("z88dk-z80asm", path=env["PATH"])
    if not path:
        sys.exit("z88dk-z80asm not found: install z88dk (https://z88dk.org) in ~/tools/z88dk, "
                 "set Z88DK to its folder, or put it on the PATH")
    return path, env

sys.path.insert(0, os.path.join(ROOT, "tools"))
from g850rom import load_banks  # noqa: E402

_font = None


def font():
    """Map 5-byte glyph -> character code, from the ROM font (bank 04, pointer at FFD4h)."""
    global _font
    if _font is None:
        d = load_banks()[4]
        base = d[0x3FD4] | d[0x3FD5] << 8
        _font = {}
        for c in range(0xF8, 0x0F, -1):          # lower codes win on duplicates
            o = base - 0xC000 + (c - 0x10) * 5
            _font[bytes(d[o:o + 5])] = c
    return _font


def ocr(lcdrows):
    """Decode 6 rows x 144 VRAM bytes into 6 strings of 24 characters."""
    f = font()
    lines = []
    for row in lcdrows:
        s = ""
        for col in range(24):
            g = bytes(row[col * 6:col * 6 + 5])
            c = f.get(g)
            if c is None:
                c = f.get(bytes(x ^ 0xFF for x in g))   # inverse video
            s += chr(c) if c is not None and 0x20 <= c < 0x7F else ("?" if c is None else "¤")
        lines.append(s)
    return lines


def parse(path):
    spec = {"setup": [], "keys": [], "expect": [], "snapshot": "user", "max": "4000000", "timer": False, "jump": False}
    for line in open(path, encoding="utf-8"):
        m = re.match(r"\s*;\s*@(\w+)\s*(.*?)\s*$", line)
        if not m:
            continue
        k, v = m.groups()
        if k == "setup":
            spec["setup"].append(v)
        elif k == "keys":
            spec["keys"] += v.split()
        elif k == "expect":
            spec["expect"].append(v)
        elif k in ("snapshot", "max"):
            spec[k] = v
        elif k in ("timer", "jump"):
            spec[k] = True
    return spec


def assemble(path):
    os.makedirs(OUT, exist_ok=True)
    name = os.path.splitext(os.path.basename(path))[0]
    z80asm, env = z88dk()
    binf = os.path.join(OUT, name + ".bin")
    r = subprocess.run([z80asm, "-b", "-l", "-I" + INCDIR, "-o" + binf, path],
                       capture_output=True, text=True, env=env)
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    for ext in (".o", ".lis"):          # keep the source tree clean
        src = os.path.splitext(path)[0] + ext
        if os.path.exists(src):
            os.replace(src, os.path.join(OUT, name + ext))
    return binf


def run(path, verbose=False):
    spec = parse(path)
    binf = assemble(path)
    snap = os.path.join(ROOT, "build", spec["snapshot"] + ".ram")
    cmds = [f"load {snap}"] + spec["setup"] + [f"loadbin 0100 {binf}"]
    if spec["timer"]:
        cmds.append("timer 1")
    if spec["keys"]:
        cmds.append("keys " + " ".join(spec["keys"]))
    verb = "jump" if spec["jump"] else "call"
    cmds += ["clrports", f"{verb} 0100 {spec['max']}", "lcd", "ports"]
    mems = []
    for e in spec["expect"]:
        if e.startswith("mem "):
            a, b = e.split()[1], "".join(e.split()[2:])
            mems.append((a, b))
            cmds.append(f"r {a} {len(b) // 2:x}")
    r = subprocess.run([RT, os.path.join(ROOT, "roms")], input="\n".join(cmds) + "\n",
                       capture_output=True, text=True)
    out = r.stdout
    callm = re.search(r"(?:call|jump) 0100: (\w+) states=(\d+) AF=(\w+) BC=(\w+) DE=(\w+) HL=(\w+) IX=(\w+) IY=(\w+)", out)
    lcd = [bytes.fromhex(m[:288]) for m in re.findall(r"^L\d:(\w+)", out, re.M)]
    screen = ocr(lcd)
    fails = []
    if not callm:
        return [f"no call result: {out[-400:]}"], screen, out
    status = callm.group(1)
    af, bc, de, hl, ix, iy = (int(callm.group(i), 16) for i in range(3, 9))
    regs = {"a": af >> 8, "f": af & 255, "bc": bc, "de": de, "hl": hl, "ix": ix, "iy": iy,
            "b": bc >> 8, "c": bc & 255, "d": de >> 8, "e": de & 255, "h": hl >> 8, "l": hl & 255,
            "cy": af & 1, "z": af >> 6 & 1}
    want_halt = any(e.strip() == "halt" for e in spec["expect"])
    if want_halt and status != "HALT":
        fails.append(f"expected HALT, got {status}")
    if not want_halt and status != "returned":
        fails.append(f"program did not return ({status})")
    dumps = dict(re.findall(r"^([0-9A-F]{4}): ([0-9A-F ]+)$", out, re.M))
    for e in spec["expect"]:
        w = e.split()
        if w[0] == "text":
            row, txt = int(w[1]), re.search(r'"(.*)"', e).group(1)
            col = int(w[2]) if w[2].isdigit() else 0
            if screen[row][col:].rstrip() != txt.rstrip():
                fails.append(f"row {row}: got {screen[row][col:].rstrip()!r}, want {txt!r}")
        elif w[0] == "mem":
            got = dumps.get(w[1].upper().zfill(4), "").replace(" ", "")
            want = "".join(w[2:]).upper()
            if got != want:
                fails.append(f"mem {w[1]}: got {got}, want {want}")
        elif w[0] == "reg":
            if regs[w[1]] != int(w[2], 16):
                fails.append(f"reg {w[1]}: got {regs[w[1]]:X}, want {w[2]}")
        elif w[0] == "pixel":
            x, y, v = int(w[1]), int(w[2]), int(w[3])
            got = lcd[y // 8][x] >> (y % 8) & 1
            if got != v:
                fails.append(f"pixel {x},{y}: got {got}, want {v}")
        elif w[0] == "out":
            if not re.search(rf"^out {int(w[1], 16):02X}:", out, re.M):
                fails.append(f"port {w[1]} never written")
        elif w[0] == "beeps":
            if re.search(r"beeps=0\b", out):
                fails.append("no beep")
    if verbose:
        print("  +" + "-" * 24 + "+")
        for s in screen:
            print("  |" + s + "|")
        print("  +" + "-" * 24 + "+")
        print("  " + out[callm.start():].splitlines()[0])
    return fails, screen, out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    verbose = "-v" in sys.argv
    files = sorted(f for f in os.listdir(EXDIR) if f.endswith(".asm"))
    if args:
        files = [f for f in files if any(f.startswith(a) for a in args)]
    bad = 0
    for f in files:
        try:
            fails, _, _ = run(os.path.join(EXDIR, f), verbose)
        except Exception as ex:  # noqa: BLE001
            fails = [str(ex)]
        print(("PASS " if not fails else "FAIL ") + f)
        for x in fails:
            print("     " + x)
        bad += bool(fails)
    print(f"{len(files) - bad}/{len(files)} examples pass")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
