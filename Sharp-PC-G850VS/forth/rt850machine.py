"""pkforth on the PC-G850VS: the rt850 emulator as a machine for pkforth's tests.

pkforth's test scripts (pkforth/tests/) run compiled programs on a "machine" (see
pkforth/tests/machine.py). This module gives them rt850, the kit's PC-G850VS emulator that runs the
real ROM, with --target g850: the scripts in this folder run pkforth's tests here.

    m = RT850()                 # from build/user.ram: USER area 0100-1FFF (a program of more
                                # than 7300 bytes runs from build/bench.ram)
    m = RT850(big=True)         # from build/bench.ram: USER area 0100-75FF (made when needed)
    r = m.run("prog.asm", dumps=[(0x7B00, 8)], setup=["brk 1"])

r.lines are the six screen rows (read back from LCD memory), r.dumps the memory asked
for (zeroed before the run), r.states the T-states of the call.
"""
import importlib.util, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.dirname(HERE)                      # Sharp-PC-G850VS/
ROOT = os.path.dirname(KIT)
PKFORTH = os.path.join(ROOT, "pkforth")          # the compiler, used as is
PKTESTS = os.path.join(PKFORTH, "tests")
BUILD = os.path.join(KIT, "build")
OUT = os.path.join(BUILD, "forth")               # this folder's test output
sys.path.insert(0, os.path.join(KIT, "tools", "rt850"))
import rtbuild  # noqa: E402   builds rt850 and the snapshots
RT = rtbuild.RT
ROMS = os.path.join(KIT, "roms")
sys.path.insert(0, os.path.join(KIT, "tools"))
sys.path.append(PKTESTS)
import runex    # noqa: E402
import machine  # noqa: E402   pkforth/tests/machine.py


def pkforth_module(name):
    """pkforth/tests/<name>.py, loaded by path: this folder has scripts of the same names."""
    key = "pkforth_" + name
    if key not in sys.modules:
        spec = importlib.util.spec_from_file_location(key, os.path.join(PKTESTS, name + ".py"))
        mod = importlib.util.module_from_spec(spec)
        sys.modules[key] = mod
        spec.loader.exec_module(mod)
    return sys.modules[key]


def rt850(cmds):
    return subprocess.run([RT, ROMS], input="\n".join(cmds) + "\n", capture_output=True, text=True,
                          cwd=os.path.dirname(RT)).stdout


def big_snapshot():
    """build/bench.ram: booted, MON USER75FF (0100-75FF for the program), the screen cleared as in
    user.ram (tools/rt850/mkboot.sh). Made again when older than booted.ram or this file."""
    snap = os.path.join(BUILD, "bench.ram")
    booted = os.path.join(BUILD, "booted.ram")
    if not os.path.exists(booted):
        sys.exit("Sharp-PC-G850VS/build/booted.ram is missing: run Sharp-PC-G850VS/tools/rt850/mkboot.sh")
    if not os.path.exists(snap) or os.path.getmtime(snap) < max(os.path.getmtime(booted), os.path.getmtime(__file__)):
        rt850(["load " + booted, "bank 3", "reg hl 7600", "reg de 0100", "call EFDC", "bank 1",
               "reg a 20", "reg bc 9000", "reg de 0000", "call BFEE", "save " + snap])
    return snap


class RT850(machine.Machine):
    target = "g850"
    pad = 0x7B00

    def __init__(self, big=False):
        rtbuild.ensure_rt850()
        rtbuild.ensure_snapshots()
        self.big = big
        self.snap = big_snapshot() if big else os.path.join(BUILD, "user.ram")
        self.name = "rt850"
        self.max_bin = 0x7300       # code + data; the stacks need the rest (a larger program than
                                    # 7300 bytes runs from the big snapshot)

    def run(self, asm, dumps=(), setup=(), max_states=None):
        binf = machine.pkasm(asm, self.target)      # pkforth's output: pkforth assembles it
        snap = self.snap
        if snap == os.path.join(BUILD, "user.ram") and os.path.getsize(binf) > 7300:
            snap = big_snapshot()   # more than user.ram's USER area 0100-1FFF holds; a snapshot the
                                    # caller chose (examples.py's USER3FFF) is kept
        # 7964h bit 7 is set in the cold-boot snapshot: the ROM's cursor blink (GETCHR, KEY) would
        # show "ALL RESET" instead of the cursor. A machine in use has it clear.
        cmds = ["load " + snap, "w 7964 00"]
        for a, n in dumps:                  # cleared first, so that a setup line can fill them
            cmds.append("w %04X %s" % (a, "00" * n))
        cmds += list(setup)
        cmds += ["loadbin 0100 " + os.path.abspath(binf), "clrports",
                 "call 0100 %X" % (max_states or 0x10000000), "lcd", "ports"]
        for a, n in dumps:
            for k in range(a, a + n, 256):
                cmds.append("r %04X %X" % (k, min(256, a + n - k)))
        out = rt850(cmds)
        res = machine.Run()
        res.size = os.path.getsize(binf)
        res.log = out
        m = re.search(r"call 0100: (\w+) states=(\d+)", out)
        if not m:
            raise RuntimeError("rt850 gave no result: " + out[-300:])
        res.status = {"returned": "returned", "HALT": "halt"}.get(m.group(1), "timeout")
        res.states = int(m.group(2))
        res.lcd = [bytes.fromhex(x) for x in re.findall(r"^L\d:(\w+)", out, re.M)]
        res.lines = runex.ocr([row[:144] for row in res.lcd])
        res.ports = {int(p, 16): (int(n), int(v, 16)) for p, n, v in re.findall(r"out (\w+): n=(\d+) last=(\w+)", out)}
        m = re.search(r"beeps=(\d+)", out)
        res.beeps = int(m.group(1)) if m else None
        mem = {int(a, 16): bytes.fromhex(h.replace(" ", "")) for a, h in re.findall(r"^([0-9A-F]{4}): ([0-9A-F ]+)$", out, re.M)}
        for a, n in dumps:
            res.dumps[a] = b"".join(mem.get(k, b"") for k in range(a, a + n, 256))
        return res
