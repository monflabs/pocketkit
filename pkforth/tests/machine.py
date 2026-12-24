"""Machines that run pkforth's compiled programs for the tests.

A machine compiles nothing: it takes the assembly file pkforth wrote for its target,
assembles it, runs it, and returns what the program printed, how long it took and the
memory asked for. pkforth's own tests run on Z80Sim, the plain Z80 machine of
tools/z80sim.c (--target z80). Other folders can run the same tests on their own
machine: Sharp-PC-G850VS/forth/ adds the PC-G850VS emulator rt850 (--target g850).

    m = Z80Sim()
    r = m.run("prog.asm", dumps=[(0xFB00, 8)])
    r.status    "returned", "halt" or "timeout"
    r.states    T-states from the call to the return
    r.lines     the output as lines (z80sim) or the screen rows (a machine with a screen)
    r.dumps     {address: bytes}
    r.size      size of the binary in bytes

A machine also gives: name (for reports), target (pkforth --target), cell_bits (the width
of a cell on its processor), cpu (its processor), pad (the address of PAD on that target), max_bin (the largest
program that fits with its stacks).

Evaluator(cpu) is not a machine that runs code: it runs the program in pkforth's own
compile-time evaluator (pkforth --run), with the cells of a processor that may have no back
end yet (--cpu eval24, eval32), so the tests also check the front end at other widths.
    r = Evaluator("eval32").run_source("prog.fs")
"""
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BUILD = os.path.join(FORTH, "build")
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: builds pkforth and z80sim with any C compiler
PKFORTH = build.PKFORTH
Z80SIM = build.Z80SIM
EZ80SIM = build.EZ80SIM


def z88dk_env():
    """z88dk-z80asm from $Z88DK, else from ~/tools/z88dk, else from the PATH."""
    root = os.environ.get("Z88DK") or os.path.expanduser("~/tools/z88dk")
    env = dict(os.environ)
    if os.path.isdir(os.path.join(root, "bin")):
        env["PATH"] = os.path.join(root, "bin") + os.pathsep + env.get("PATH", "")
        env.setdefault("ZCCCFG", os.path.join(root, "lib", "config"))
    if not shutil.which(build.exe("z88dk-z80asm"), path=env["PATH"]) and not shutil.which("z88dk-z80asm", path=env["PATH"]):
        raise RuntimeError("z88dk-z80asm not found: install z88dk (https://z88dk.org) and put it on the "
                           "PATH, or set Z88DK to its folder")
    return env


def z80asm():
    """The full path of z88dk-z80asm (Windows does not search a PATH given to a child)."""
    env = z88dk_env()
    return shutil.which("z88dk-z80asm", path=env["PATH"]) or "z88dk-z80asm"


def assemble(asm, incdirs=(), cpu=None):
    """Assemble asm into a .bin next to it; returns the path of the .bin. cpu: z80asm's -m
    option (ez80 for the eZ80 in ADL mode)."""
    binf = os.path.splitext(asm)[0] + ".bin"
    r = subprocess.run([z80asm(), "-b", *(["-m" + cpu] if cpu else []), *["-I" + d for d in incdirs], "-o" + binf, asm],
                       capture_output=True, text=True, env=z88dk_env())
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    obj = os.path.splitext(asm)[0] + ".o"
    if os.path.exists(obj):
        os.remove(obj)
    return binf


class Run:
    def __init__(self):
        self.status = ""
        self.states = 0
        self.lines = []
        self.dumps = {}
        self.size = 0
        self.log = ""
        self.lcd = None         # machines with an LCD: the bytes of each 8-dot row (rt850)
        self.ports = None       # machines that count port writes: {port: (count, last value)}
        self.beeps = None       # rt850: rising edges of the speaker (port 18h bits 6-7)

    def pixel(self, x, y):
        return self.lcd[y // 8][x] >> (y % 8) & 1


class Machine:
    name = "?"
    target = "?"
    cpu = "z80"                 # its processor, as src/cpu.c names it
    cell_bits = 16
    big_endian = False
    evaluates = False           # True: run_source() instead of run() (Evaluator)
    floats = True               # False: its back end has no floating point yet
    pad = 0
    max_bin = 0

    def run(self, asm, dumps=(), setup=(), max_states=None):
        raise NotImplementedError

    def assemble(self, asm):
        """the binary of asm (a Z80 machine's, by default: z80asm)"""
        return assemble(asm)


class Z80Sim(Machine):
    """pkforth's plain Z80 machine: 64 KB of RAM, console on port 1 (tools/z80sim.c)."""
    name = "z80sim"
    target = "z80"
    pad = 0xFB00
    max_bin = 0xF000            # 0100h up to PAD, leaving room for the data
    sim_args = ()

    def __init__(self):
        build.ensure_z80sim()

    def sim(self):
        """the emulator's program"""
        return Z80SIM

    def assemble(self, asm):
        """the .bin of asm"""
        return assemble(asm)

    def run(self, asm, dumps=(), setup=(), max_states=None):
        if setup:
            raise ValueError("%s has no setup commands: %s" % (self.name, setup))
        binf = self.assemble(asm)
        args = [self.sim(), *self.sim_args, "--max", str(max_states or 4000000000)]
        for a, n in dumps:
            args += ["--dump", str(a), str(n)]
        p = subprocess.run(args + [binf], capture_output=True)
        res = Run()
        res.size = os.path.getsize(binf)
        err = p.stderr.decode("latin-1")
        res.log = err
        prefix = os.path.basename(self.sim()).split(".")[0] + ":"
        for line in err.splitlines():
            w = line.split()
            if line.startswith(prefix):
                res.status = w[1]
                res.states = int(line.rsplit("states=", 1)[1])
            elif w and w[0] == "dump":
                res.dumps[int(w[1], 16)] = bytes.fromhex(w[2]) if len(w) > 2 else b""
        res.lines = p.stdout.decode("latin-1").replace("\r", "").split("\n")
        return res


class EZ80Sim(Z80Sim):
    """pkforth's plain eZ80 machine in ADL mode: 16 MB of RAM, console on port 1
    (tools/ez80sim.c). 24-bit cells; its time is in bus cycles, roughly."""
    name = "ez80sim"
    target = "ez80"
    cpu = "ez80"
    cell_bits = 24
    floats = False
    pad = 0xFB00
    max_bin = 0xF000            # z80asm puts at most 64 KB in a section

    def __init__(self):
        build.ensure_ez80sim()

    def sim(self):
        return EZ80SIM

    def assemble(self, asm):
        return assemble(asm, cpu="ez80")


class TI84CESim(EZ80Sim):
    """A program for the TI-84 Plus CE (--target ti84ce) on ez80sim, with stand-ins for the
    TI-OS routines it calls (ez80sim --ti84ce): pkforth's code, not TI-OS, is tested."""
    name = "ez80sim --ti84ce"
    target = "ti84ce"
    pad = 0xD0EA1F
    sim_args = ("--ti84ce",)


def asm68k(asm, reloc=None):
    """Assemble asm with pkforth's 68000 assembler (tools/asm68k.py) into a .bin next to it;
    returns the path of the .bin. reloc: also write the relocation list there."""
    binf = os.path.splitext(asm)[0] + ".bin"
    r = subprocess.run([sys.executable, os.path.join(FORTH, "tools", "asm68k.py"), asm, "-o", binf,
                        *(["--reloc", reloc] if reloc else [])], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    return binf


class M68kSim(Z80Sim):
    """pkforth's plain 68000 machine: 16 MB of RAM, a console byte at FFFF01h
    (tools/m68ksim.c, Musashi's 68000). 32-bit cells, high byte first; time in clock cycles."""
    name = "m68ksim"
    target = "m68k"
    cpu = "m68k"
    cell_bits = 32
    big_endian = True
    floats = False
    pad = 0x0F0000
    max_bin = 0xE0000           # 001000h up to PAD

    def __init__(self):
        build.ensure_m68ksim()

    def sim(self):
        return build.M68KSIM

    def assemble(self, asm):
        return asm68k(asm)


class TI92PSim(M68kSim):
    """A program for the TI-92 Plus (--target ti92p): assembled at 0 with its relocations,
    packed into a .9xz by tools/to9xz.py, then loaded, relocated and run by m68ksim --ti92p,
    with stand-ins for the AMS ROM calls it makes: pkforth's code, the packer and the
    relocations are tested, not AMS. PAD is inside the program: no fuzz."""
    name = "m68ksim --ti92p"
    target = "ti92p"
    pad = None
    max_bin = 0x7000            # relocations reach 32 KB
    sim_args = ("--ti92p",)

    def assemble(self, asm):
        base = os.path.splitext(asm)[0]
        asm68k(asm, reloc=base + ".rel")
        r = subprocess.run([sys.executable, os.path.join(FORTH, "tools", "to9xz.py"), base + ".bin", base + ".rel",
                            "-o", base + ".9xz", "--name", "prog"], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError("packing failed:\n" + r.stdout + r.stderr)
        return base + ".9xz"


def asm5801(asm):
    """Assemble asm with pkforth's LH5801 assembler (tools/asm5801.py) into a .bin next to it;
    returns the path of the .bin."""
    binf = os.path.splitext(asm)[0] + ".bin"
    r = subprocess.run([sys.executable, os.path.join(FORTH, "tools", "asm5801.py"), asm, "-o", binf],
                       capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    return binf


class LH5801Sim(Z80Sim):
    """pkforth's plain LH5801 machine: 64 KB of RAM, a console byte at F001h in ME1
    (tools/lh5801sim.cpp, MAME's LH5801). 16-bit cells, high byte first; time in the
    LH5801's cycles."""
    name = "lh5801sim"
    target = "lh5801"
    cpu = "lh5801"
    big_endian = True
    floats = False
    pad = 0xF000
    max_bin = 0xBE00            # 0100h up to the data stack at C000h

    def __init__(self):
        build.ensure_lh5801sim()

    def sim(self):
        return build.LH5801SIM

    def assemble(self, asm):
        return asm5801(asm)


class PC1500Sim(LH5801Sim):
    """A program for the PC-1500 (--target pc1500), called as BASIC's CALL would, on
    lh5801sim --pc1500 with stand-ins for the ROM routines it calls: pkforth's code is tested,
    not the ROM. The display is one line of 26 characters: each line the program shows, when
    it waits for a key, is a line of the output. PAD is inside the program: no fuzz. The
    emulator has RAM up to 7000h; a PC-1500 without a memory module has it up to 47FFh."""
    name = "lh5801sim --pc1500"
    target = "pc1500"
    pad = None
    max_bin = 0x2F00            # 40C5h up to 7000h
    sim_args = ("--pc1500",)


MACHINES = {"z80": Z80Sim, "ez80": EZ80Sim, "ti84ce": TI84CESim, "m68k": M68kSim, "ti92p": TI92PSim, "lh5801": LH5801Sim, "pc1500": PC1500Sim}     # pkforth's own machines, by --target


def for_target(target):
    """pkforth's own machine for a target."""
    if target not in MACHINES:
        raise ValueError("no machine for --target %s here: %s" % (target, ", ".join(MACHINES)))
    return MACHINES[target]()


class Evaluator(Machine):
    """pkforth's compile-time evaluator (pkforth --run) with the cells of a CPU: z80 (16 bits),
    eval24 (24 bits) or eval32 (32 bits, high byte first). It runs the source, not compiled
    code: no memory dumps, sizes, screen or ports."""
    target = "z80"              # the platform whose prelude is compiled
    evaluates = True
    CPUS = {"z80": (16, False), "ez80": (24, False), "m68k": (32, True), "lh5801": (16, True), "eval24": (24, False), "eval32": (32, True)}   # src/cpu.c

    def __init__(self, cpu="eval32"):
        if cpu not in self.CPUS:
            raise ValueError("unknown CPU %s: %s" % (cpu, ", ".join(self.CPUS)))
        self.cpu = cpu
        self.cell_bits, self.big_endian = self.CPUS[cpu]
        self.name = "the evaluator (--cpu %s, %d-bit cells%s)" % (cpu, self.cell_bits,
                                                                 ", high byte first" if self.big_endian else "")

    def run_source(self, path, opts=()):
        p = subprocess.run([PKFORTH, "--target", self.target, *opts, "--run", "--cpu", self.cpu, path],
                           capture_output=True)
        res = Run()
        res.log = p.stderr.decode("latin-1")
        res.status = "returned" if p.returncode == 0 else "failed:\n" + res.log
        res.lines = p.stdout.decode("latin-1").replace("\r", "").split("\n")
        return res
