#!/usr/bin/env python3
"""Run Forth source in the real Forth850 on the rt850 emulator: a reference for pkforth.

    python3 Sharp-PC-G850VS/forth/f850.py prog.fs [-v]      # run a file, show errors, screen and HERE
    python3 Sharp-PC-G850VS/forth/f850.py --rebuild         # rebuild the snapshot
    python3 Sharp-PC-G850VS/forth/f850.py --suite core      # a Forth 2012 suite file, unmodified
    python3 Sharp-PC-G850VS/forth/f850.py --suite --compat  # all files, with f850compat.fs first

As a module:  r = run(lines, dump=[(0x7B00, 96)])  ->  Result (see below).

Forth850 (c) Robert van Engelen, BSD 3-Clause, https://github.com/Robert-van-Engelen/Forth850.
The binary forth850-full.bin (BSD licence) is in ext/forth850/ here.
The Forth 2012 suite files are pkforth's (pkforth/tests/ext/forth2012-test-suite/).

How it works. A snapshot (Sharp-PC-G850VS/build/forth850.ram) holds a booted PC-G850VS with USER75FF
reserved, forth850-full.bin at 0100h, and a small word RUNSRC typed in once with keys.
For a run, the source lines are written into RAM at 6000h as records
    line number (2 bytes), length (2 bytes), text
and RUNSRC passes each line to EVALUATE under CATCH, so the source is compiled by
Forth850's own interpreter, line by line, as if it were typed. A record of length FFFFh
ends a chunk: RUNSRC waits in KEY, the driver loads the next chunk and resumes with
rt850's "cont". FFFEh ends the source. Typing everything with keys would be exact too,
but costs about 400,000 T-states per key.

RAM used besides Forth850's own (its dictionary must stay below 6000h; checked):
    6000-6EFF  source chunk
    7000       number of lines that ended in an exception (CATCH)
    7002       line being evaluated
    7004       RUNSRC status: 1 waiting for the next chunk, 2 finished
    7006       HERE at the end
    7008       number of T{ }T tests run
    7010-710F  64 x (line, exception code)
    7200       number of failed tests (the T{ }T harness of tester850.fs)
    7202-738F  200 x line of a failed test
"""
import os, subprocess, sys

HERE_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE_DIR)
import rt850machine as rm  # noqa: E402
KIT = rm.KIT
RT = rm.RT
ROMS = rm.ROMS
EXT = os.path.join(HERE_DIR, "ext", "forth850")      # forth850-full.bin, in the repo
BIN = os.path.join(EXT, "forth850-full.bin")
BOOTED = os.path.join(KIT, "build", "booted.ram")
SNAP = os.path.join(KIT, "build", "forth850.ram")
WORK = os.path.join(rm.OUT, "f850")
sys.path.insert(0, os.path.join(KIT, "research", "tools"))

SETUP = "forth850-full.bin is missing from Sharp-PC-G850VS/forth/ext/forth850/ (it is part of the repository)"

BUF, BUF_END = 0x6000, 0x6F00
RES, FAIL, FAIL_MAX, CAUGHT_MAX = 0x7000, 0x7200, 200, 64
MAXT = "40000000"           # T-states per call/cont (hex): about 2 minutes of machine time

# typed into Forth850 once, when the snapshot is made (short lines: the line editor)
BOOT = [
    ": CAUGHT ( n -- ) $7000 @ DUP 64 < IF 4 * $7010 +",
    "  $7002 @ OVER ! 2+ ! ELSE 2DROP THEN 1 $7000 +! ;",
    "VARIABLE SRC",
    ": RUNSRC $6000 SRC ! BEGIN SRC @ 2+ @ DUP $FFFE =",
    "  IF DROP 2 $7004 ! EXIT THEN $FFFF = IF 1 $7004 !",
    "  KEY DROP 0 $7004 ! $6000 SRC ! ELSE",
    "  SRC @ @ $7002 ! SRC @ 4 + SRC @ 2+ @ DUP 4 + SRC +!",
    "  ['] EVALUATE CATCH ?DUP IF CAUGHT 2DROP 0 STATE !",
    "  THEN THEN AGAIN ;",
]


class Rt850:
    """An rt850 process driven through a pipe, one command batch at a time."""

    def __init__(self):
        self.p = subprocess.Popen([RT, ROMS], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  text=True, cwd=os.path.dirname(RT))
        self.n = 0

    def do(self, *cmds):
        self.n += 1
        mark = "__sync%d__" % self.n
        self.p.stdin.write("\n".join(cmds) + "\necho %s\n" % mark)
        self.p.stdin.flush()
        out = []
        while True:
            line = self.p.stdout.readline()
            if not line:
                raise RuntimeError("rt850 stopped: " + "".join(out)[-300:])
            if line.strip() == mark:
                return out
            out.append(line.rstrip("\n"))

    def mem(self, addr, n):
        data = []
        for a in range(addr, addr + n, 256):
            line = self.do("r %04X %X" % (a, min(256, addr + n - a)))[-1]
            data += [int(x, 16) for x in line.split(":")[1].split()]
        return bytes(data)

    def word(self, addr):
        b = self.mem(addr, 2)
        return b[0] | b[1] << 8

    def screen(self):
        import runex
        rows = [bytes.fromhex(l.split(":")[1])[:144] for l in self.do("lcd") if l.startswith("L")]
        return runex.ocr(rows)

    def close(self):
        self.p.stdin.close()
        self.p.wait()


def key_codes(text):
    import keys
    return keys.keys(text)


def make_snapshot():
    if not os.path.exists(BIN):
        sys.exit(SETUP)
    if not os.path.exists(BOOTED):
        sys.exit("Sharp-PC-G850VS/build/booted.ram is missing: run Sharp-PC-G850VS/tools/rt850/mkboot.sh")
    rt = Rt850()
    typed = " ".join(key_codes(l) + " 28" for l in BOOT)
    rt.do("load " + BOOTED)
    # The cold-boot snapshot still has 7964h bit 7 set: with (7FFDh) = 0 the cursor blink then
    # draws the ALL RESET screen (../docs/g850/03-display.md), which eats typed keys. Clear it.
    flags = rt.mem(0x7964, 1)[0] & 0x7F
    out = rt.do("w 7964 %02X" % flags,
                "bank 3", "reg hl 7600", "reg de 0100", "call EFDC", "bank 1",   # MON USER75FF
                "loadbin 0100 " + BIN,
                "keys " + typed,
                "call 0100 " + MAXT)
    scr = rt.screen()
    if any("?" in l or "ERR" in l.upper() for l in scr[-3:]) and not any("OK" in l for l in scr[-2:]):
        sys.exit("the bootstrap did not compile:\n" + "\n".join(scr))
    rt.do("save " + SNAP)
    rt.close()


class Result:
    def __init__(self):
        self.caught = []        # (line, exception code) of lines that ended in an exception
        self.failed = []        # lines of failed T{ }T tests (tester850.fs)
        self.nfailed = 0
        self.ntests = 0
        self.status = 0         # 2 = the whole source was run
        self.here = 0
        self.screen = []
        self.dumps = {}         # addr -> bytes
        self.log = []


def chunks(lines):
    """Records for (line number, text) pairs, cut into chunks that fit the buffer."""
    out, cur = [], bytearray()
    for n, text in lines:
        b = text.rstrip("\r\n").encode("latin-1", "replace")
        rec = bytes([n & 255, n >> 8 & 255, len(b) & 255, len(b) >> 8]) + b
        if len(rec) + 4 > BUF_END - BUF:
            raise ValueError("line %d is too long" % n)
        if len(cur) + len(rec) + 4 > BUF_END - BUF:
            out.append(cur + b"\0\0\xff\xff")
            cur = bytearray()
        cur += rec
    out.append(cur + b"\0\0\xfe\xff")
    return out


def run(lines, dump=(), name="run", keys="", setup=()):
    """lines: source lines (strings, numbered from 1) or (number, text) pairs. keys: key codes
    (hex, as rt850's keys command) typed after the source starts, for programs that read the
    keyboard; a program still waiting afterwards is answered with RETURN. setup: rt850 commands
    run after the snapshot is loaded."""
    if not os.path.exists(SNAP) or os.path.getmtime(SNAP) < os.path.getmtime(os.path.abspath(__file__)):
        make_snapshot()
    pairs = [(i + 1, l) if isinstance(l, str) else l for i, l in enumerate(lines)]
    pairs.append((0, "HERE $7006 !"))
    os.makedirs(WORK, exist_ok=True)
    files = []
    for i, c in enumerate(chunks(pairs)):
        f = os.path.join(WORK, "%s_%d.bin" % (name, i))
        open(f, "wb").write(c)
        files.append(f)
    res = Result()
    rt = Rt850()
    res.log += rt.do("load " + SNAP, *setup)
    res.log += rt.do("w %04X %s" % (RES, "00" * (0x73C0 - RES)),
                     "loadbin %04X %s" % (BUF, files[0]),
                     "keys " + key_codes("RUNSRC") + " 28 " + keys, "call 0100 " + MAXT)
    def answer_input():
        # a test that reads the keyboard (ACCEPT, KEY) waits in HALT: answer with RETURN
        for _ in range(5):
            if rt.word(RES + 4) != 0 or "HALT" not in res.log[-1]:
                return
            res.log += rt.do("keys 28", "cont " + MAXT)
    answer_input()
    for f in files[1:]:
        if rt.word(RES + 4) != 1:
            break
        res.log += rt.do("loadbin %04X %s" % (BUF, f), "keys 1E", "cont " + MAXT)
        answer_input()
    res.status = rt.word(RES + 4)
    res.here = rt.word(RES + 6)
    res.ntests = rt.word(RES + 8)
    nc = rt.word(RES)
    m = rt.mem(RES + 0x10, 4 * min(nc, CAUGHT_MAX))
    res.caught = [(m[i] | m[i + 1] << 8, (m[i + 2] | m[i + 3] << 8) - (65536 if m[i + 3] & 0x80 else 0))
                  for i in range(0, len(m), 4)]
    res.nfailed = rt.word(FAIL)
    m = rt.mem(FAIL + 2, 2 * min(res.nfailed, FAIL_MAX))
    res.failed = [m[i] | m[i + 1] << 8 for i in range(0, len(m), 2)]
    res.screen = rt.screen()
    for a, n in dump:
        res.dumps[a] = rt.mem(a, n)
    rt.close()
    if res.here >= BUF:
        raise RuntimeError("Forth850's dictionary reached %04Xh, into the source buffer" % res.here)
    return res


HARNESS_LINE = 60000        # harness lines are numbered from here, to tell them from the test file


def suite_lines(name, compat=False):
    """The harness, then (for files after core) the core constants, then the suite file."""
    suite = rm.pkforth_module("suite")
    pre = open(os.path.join(HERE_DIR, "tester850.fs")).read().split("\n")
    if compat:
        pre += open(os.path.join(HERE_DIR, "f850compat.fs")).read().split("\n")
    if name != "core":
        pre += open(os.path.join(rm.PKTESTS, "suite", "coredefs.fs")).read().split("\n")
    src = open(os.path.join(suite.SUITE, suite.FILES[name]), encoding="latin-1").read().split("\n")
    return [(HARNESS_LINE + i, l) for i, l in enumerate(pre)] + [(i + 1, l) for i, l in enumerate(src)]


def main():
    args = sys.argv[1:]
    if "--suite" in args:
        suite = rm.pkforth_module("suite")
        names = [a for a in args if not a.startswith("-")] or suite.DEFAULT
        for nm in names:
            r = run(suite_lines(nm, "--compat" in args), name=nm)
            print("%s: %d tests, %d failed%s; %d lines ended in an exception%s"
                  % (suite.FILES[nm], r.ntests, r.nfailed,
                     (" (lines " + " ".join(map(str, r.failed)) + ")") if r.failed else "",
                     len(r.caught), "" if r.status == 2 else ", STOPPED"))
            for n, code in r.caught:
                print("  line %d: exception %d" % (n, code))
        return
    if "--rebuild" in args:
        make_snapshot()
        print("snapshot saved:", SNAP)
        return
    path = [a for a in args if not a.startswith("-")][0]
    r = run(open(path, encoding="latin-1").read().split("\n"), name=os.path.basename(path).split(".")[0])
    print("status %s, HERE %04Xh, %d lines ended in an exception, %d failed tests"
          % ("finished" if r.status == 2 else "STOPPED (%d)" % r.status, r.here, len(r.caught), r.nfailed))
    for n, code in r.caught:
        print("  line %d: exception %d" % (n, code))
    if "-v" in args:
        print("\n".join("|" + l + "|" for l in r.screen))


if __name__ == "__main__":
    main()
