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
# PKFORTH_EXE: another build of pkforth for the scripts to use (tests/sanitize.py sets it)
PKFORTH = os.environ.get("PKFORTH_EXE") or build.PKFORTH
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
    """Assemble asm with z88dk-z80asm into a .bin next to it; returns the path of the .bin.
    cpu: z80asm's -m option (ez80 for the eZ80 in ADL mode). pkforth assembles its own
    output (pkasm): z88dk is the reference that tests/asm_parity.py compares it with."""
    binf = os.path.splitext(asm)[0] + ".bin"
    r = subprocess.run([z80asm(), "-b", *(["-m" + cpu] if cpu else []), *["-I" + d for d in incdirs], "-o" + binf, asm],
                       capture_output=True, text=True, env=z88dk_env())
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    obj = os.path.splitext(asm)[0] + ".o"
    if os.path.exists(obj):
        os.remove(obj)
    return binf


def pkasm(asm, target, ext=".bin", name=None, options=()):
    """Assemble asm with pkforth's own assembler, for target's processor, into a file next to
    it (.bin, or .8xp, .9xz, .prg); returns its path."""
    out = os.path.splitext(asm)[0] + ext
    r = subprocess.run([PKFORTH, "--target", target, *options, asm, "-o", out, *(["--name", name] if name else [])], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("assembly failed:\n" + r.stdout + r.stderr)
    return out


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
    cpu_option = model = None   # pkforth's --cpu and --model, on the 8086 family

    @property
    def options(self):
        """pkforth's options that compile for it"""
        return ["--target", self.target, *(["--cpu", self.cpu_option] if self.cpu_option else []),
                *(["--model", self.model] if self.model else [])]

    @property
    def key(self):
        """a name for it in a file name: the target, and what else the options choose"""
        return "-".join(x for x in (self.target, self.cpu_option, self.model) if x)

    def run(self, asm, dumps=(), setup=(), max_states=None):
        raise NotImplementedError

    def assemble(self, asm):
        """the binary of asm: pkforth's own assembler, for the machine's processor"""
        return pkasm(asm, self.target)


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
    pad = 0xFB00
    max_bin = 0xF000            # the program below PAD

    def __init__(self):
        build.ensure_ez80sim()

    def sim(self):
        return EZ80SIM



class TI84CESim(EZ80Sim):
    """A program for the TI-84 Plus CE (--target ti84ce) on ez80sim, with stand-ins for the
    TI-OS routines it calls (ez80sim --ti84ce): pkforth's code, not TI-OS, is tested."""
    name = "ez80sim --ti84ce"
    target = "ti84ce"
    pad = 0xD0EA1F
    sim_args = ("--ti84ce",)


class M68kSim(Z80Sim):
    """pkforth's plain 68000 machine: 16 MB of RAM, a console byte at FFFF01h
    (tools/m68ksim.c, Musashi's 68000). 32-bit cells, high byte first; time in clock cycles."""
    name = "m68ksim"
    target = "m68k"
    cpu = "m68k"
    cell_bits = 32
    big_endian = True
    pad = 0x0F0000
    max_bin = 0xE0000           # 001000h up to PAD

    def __init__(self):
        build.ensure_m68ksim()

    def sim(self):
        return build.M68KSIM

    def assemble(self, asm):
        return pkasm(asm, self.target)


class TI92PSim(M68kSim):
    """A program for the TI-92 Plus (--target ti92p): assembled at 0 with its relocations,
    packed into a .9xz by pkforth, then loaded, relocated and run by m68ksim --ti92p,
    with stand-ins for the AMS ROM calls it makes: pkforth's code, the packer and the
    relocations are tested, not AMS. PAD is inside the program: no fuzz."""
    name = "m68ksim --ti92p"
    target = "ti92p"
    pad = None
    max_bin = 0x7000            # relocations reach 32 KB
    sim_args = ("--ti92p",)

    def assemble(self, asm):
        return pkasm(asm, self.target, ".9xz", name="prog")


class LH5801Sim(Z80Sim):
    """pkforth's plain LH5801 machine: 64 KB of RAM, a console byte at F001h in ME1
    (tools/lh5801sim.cpp, MAME's LH5801). 16-bit cells, high byte first; time in the
    LH5801's cycles."""
    name = "lh5801sim"
    target = "lh5801"
    cpu = "lh5801"
    big_endian = True
    pad = 0xF000
    max_bin = 0xBE00            # 0100h up to the data stack at C000h

    def __init__(self):
        build.ensure_lh5801sim()

    def sim(self):
        return build.LH5801SIM

    def assemble(self, asm):
        return pkasm(asm, self.target)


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


class PC1500ROMSim(PC1500Sim):
    """The same program under the PC-1500's own ROM (lh5801sim --pc1500 --rom), as a person runs it:
    NEW &XXXX, then CALL &40C5 typed at the ROM's prompt. setup: "basic LINE" types a line of BASIC
    before the CALL. The time is the program's, with the ROM's routines that it calls. The ROM images
    are not in the repository: rom_path() says where they are looked for."""
    target = "pc1500"
    version = "a04"
    max_bin = 0x2E00            # a page less than on the stand-ins: BASIC's memory above the program

    def __init__(self):
        super().__init__()
        self.name = "lh5801sim, PC-1500's ROM " + self.version.upper()
        self.key = "pc1500-" + self.version
        if not self.available():
            raise ValueError("--target %s needs the machine's ROM: %s" % (self.key, self.rom_path()))

    key = None

    @classmethod
    def rom_path(cls):
        """$PC1500_ROMS, or the repository's Sharp-PC-1500/roms (not in git)"""
        return os.path.join(os.environ.get("PC1500_ROMS") or os.path.join(os.path.dirname(FORTH), "Sharp-PC-1500", "roms"), cls.version + ".bin")

    @classmethod
    def available(cls):
        return os.path.exists(cls.rom_path())

    def run(self, asm, dumps=(), setup=(), max_states=None):
        typed = "".join("\x18" + s.split(None, 1)[1] + "\n" for s in setup if s.startswith("basic "))
        self.sim_args = ("--pc1500", "--rom", self.rom_path(), "--type", typed + "\x18CALL &40C5\n")
        return super().run(asm, dumps, [s for s in setup if not s.startswith("basic ")], max_states)

    def basic(self, lines, dumps):
        """The memory asked for, {address: bytes}, after these lines of BASIC, without a program"""
        args = [self.sim(), "--pc1500", "--rom", self.rom_path(), "--type", "".join("\x18" + l + "\n" for l in lines)]
        for a, n in dumps:
            args += ["--dump", str(a), str(n)]
        p = subprocess.run(args + ["-"], capture_output=True, text=True, encoding="latin-1")
        if " returned " not in p.stderr:
            raise RuntimeError(p.stderr)
        d = [l.split() for l in p.stderr.splitlines() if l.startswith("dump ")]
        return {int(w[1], 16): bytes.fromhex(w[2]) for w in d}


class PC1500A01Sim(PC1500ROMSim):
    version = "a01"


class PC1500A03Sim(PC1500ROMSim):
    version = "a03"


class M6502Sim(Z80Sim):
    """pkforth's plain 6502 machine: 64 KB of RAM, a console byte at FFF0h (tools/m6502sim.c,
    an NMOS 6502). 16-bit cells, low byte first; time in the 6502's cycles."""
    name = "m6502sim"
    target = "6502"
    cpu = "6502"
    pad = 0xF000
    max_bin = 0xD800            # 0800h up to the frames of recursive words at E000h

    def __init__(self):
        build.ensure_m6502sim()

    def sim(self):
        return build.M6502SIM

    def assemble(self, asm):
        return pkasm(asm, self.target)


class C64Sim(M6502Sim):
    """A program for the Commodore 64 (--target c64), a .prg RUN from BASIC, on m6502sim --c64
    with stand-ins for the KERNAL routines it calls (CHROUT): pkforth's code is tested, not the
    C64's ROM. The emulator checks that the program gives BASIC's zero page back as it found
    it."""
    name = "m6502sim --c64"
    target = "c64"
    pad = 0xC200
    max_bin = 0x97FF            # 0801h up to BASIC's ROM at A000h
    sim_args = ("--c64",)

    def assemble(self, asm):
        return pkasm(asm, self.target, ".prg")


class M6809Sim(Z80Sim):
    """pkforth's plain 6809 machine: 64 KB of RAM, a console byte at FF00h (tools/m6809sim.c).
    16-bit cells, high byte first; time in the 6809's cycles. It checks that a program gives the
    return stack back as it found it."""
    name = "m6809sim"
    target = "6809"
    cpu = "6809"
    big_endian = True
    pad = 0xF000
    max_bin = 0xE000            # 0800h up to the data stack, which grows down from F000h

    def __init__(self):
        build.ensure_m6809sim()

    def sim(self):
        return build.M6809SIM

    def assemble(self, asm):
        return pkasm(asm, self.target)


class I86Sim(Z80Sim):
    """pkforth's plain 8086 machine: 1 MB of RAM, console on port 1 (tools/i86sim.c), which stops
    at an instruction the processor does not have. 16-bit cells, low byte first; time in the
    8086's cycles. The code and the data are in one segment (--model tiny)."""
    name = "i86sim"
    target = "8086"
    cpu = family = "8086"
    model = "tiny"
    pad = 0xF000
    max_bin = 0xE800            # 0100h up to the data stack, which grows down from F000h

    def __init__(self):
        build.ensure_i86sim()

    def sim(self):
        return build.I86SIM


class I86SmallSim(I86Sim):
    """the same with the data in a segment of its own (--model small)"""
    name = "i86sim, small model"
    model = "small"


class I186Sim(I86Sim):
    """an 80186: its instructions are used (--cpu 80186)"""
    name = "i86sim --cpu 80186"
    cpu = "80186"
    cpu_option = "80186"
    sim_args = ("--cpu", "80186")

    def assemble(self, asm):
        return pkasm(asm, self.target, options=("--cpu", "80186"))


class I186SmallSim(I186Sim):
    """the same with the data in a segment of its own (--model small)"""
    name = "i86sim --cpu 80186, small model"
    model = "small"


class HD61700Sim(Z80Sim):
    """pkforth's plain HD61700 machine: 64 KB of RAM, a console byte at FFF0h (tools/hd61700sim.c,
    which also checks that the program gives back the registers BASIC needs). 16-bit cells, low
    byte first; time in the HD61700's clock cycles."""
    name = "hd61700sim"
    target = "hd61700"
    cpu = "hd61700"
    pad = 0xF000
    max_bin = 0xD000            # 1000h up to the data stack, which grows down from F000h

    def __init__(self):
        build.ensure_hd61700sim()

    def sim(self):
        return build.HD61700SIM


class DosSim(I86Sim):
    """A DOS program (--target dos), a .com, on i86sim --dos with stand-ins for the DOS and BIOS
    functions it calls: pkforth's code is tested, not DOS. setup: the text typed on the keyboard,
    <13> for the character 13."""
    name = "i86sim --dos"
    target = "dos"
    model = None
    pad = None                  # after the program
    max_bin = 0xEF00
    sim_args = ("--dos",)

    def assemble(self, asm):
        return pkasm(asm, self.target, ".com")

    def run(self, asm, dumps=(), setup=(), max_states=None):
        self.sim_args = ("--dos", *(("--in", "".join(setup)) if setup else ()))
        return super().run(asm, dumps, (), max_states)


class FX890PSim(Z80Sim):
    """A program for the Casio FX-890P (--target fx890p) under the machine's own ROM, on z1sim
    (tools/z1sim.c): CLEAR makes the assembler area, the program is put there, and CALL runs it.
    r.lines is what it writes through the ROM, or, with screen = True, the 4 rows of the display;
    r.lcd its dots. setup: z1sim's commands (key, run...) to give while the program runs. The ROM
    image is not in the repository: roms() says where it is looked for."""
    name = "z1sim, FX-890P"
    target = "fx890p"
    cpu = "80186"
    family = "8086"
    pad = None                  # after the program
    area = 45056                # the assembler area that CLEAR makes
    max_bin = area - 1664 - 1024
    ram, rom = "fx890p", "romz1.bin"
    screen = False

    def __init__(self):
        if not self.available():
            raise ValueError("--target %s needs the machine's ROM: %s" % (self.target, self.rom_path()))
        build.ensure_z1sim()

    @classmethod
    def rom_path(cls):
        """$CASIO_ROMS, or the repository's Casio-Z-1GR/roms (not in git)"""
        return os.path.join(os.environ.get("CASIO_ROMS") or os.path.join(os.path.dirname(FORTH), "Casio-Z-1GR", "roms"), cls.rom)

    @classmethod
    def available(cls):
        return os.path.exists(cls.rom_path())

    def z1sim(self, commands):
        """z1sim's output for commands, given after ALL RESET and CLEAR"""
        start = ["hold reset", "run 1000", "release", "run 100", "key ret cls",
                 "type clear 1024,%d,%d" % (self.area, self.area + 2048), "key ret", "run 100", "key cls"]
        p = subprocess.run([build.Z1SIM, "--model", self.ram, self.rom_path()],
                           input="\n".join(start + commands) + "\n", capture_output=True, text=True, encoding="latin-1")
        if p.returncode:
            raise RuntimeError("z1sim: " + p.stdout[-500:] + p.stderr)
        return p.stdout.splitlines()

    def run(self, asm, dumps=(), setup=(), max_states=None):
        binf = self.assemble(asm)
        res = Run()
        res.size = os.path.getsize(binf)
        if res.size > self.max_bin:
            res.status = "too-large"
            return res
        shown = os.path.splitext(asm)[0] + ".txt"
        out = self.z1sim(["load 2000 " + binf, "type call 8192", "console " + shown, "hold ret", "wait 2000 1000", "release",
                          *setup, "return %d" % ((max_states or 2000000000) // 3686), "console off", "text", "lcd", "regs",
                          *("dump %X %X" % d for d in dumps)])
        for line in out:
            w = line.split()
            if w[0] == "reached":
                start = int(w[1].split("=")[1])
            elif line == "not reached":
                raise RuntimeError("z1sim: CALL did not reach the program")
            elif w[0] == "returned" or line.startswith("not returned"):
                res.status = "returned" if w[0] == "returned" else "timeout"
                res.states = int(w[-1].split("=")[1]) - start
            elif w[0] == "dump":
                res.dumps[int(w[1], 16)] = bytes.fromhex(w[2]) if len(w) > 2 else b""
            elif "beeps=" in line:
                res.beeps = int(line.rsplit("beeps=", 1)[1])
        rows = [l for l in out if len(l) == 192 and set(l) <= set("#.")]
        res.lcd = [[sum((rows[y + b][x] == "#") << b for b in range(8)) for x in range(192)] for y in range(0, 32, 8)]
        if self.screen:
            res.lines = [l[3:-1] for l in out if l[1:3] == " |"]
        else:
            with open(shown, encoding="latin-1") as f:
                res.lines = f.read().split("\n")
        return res


class Z1GRSim(FX890PSim):
    """the same for the Z-1GR (--target z1gr), under its ROM and with its 32 KB of RAM"""
    name = "z1sim, Z-1GR"
    target = "z1gr"
    area = 21504
    max_bin = area - 1664 - 1024
    ram, rom = "z1gr", "romz1gr.bin"


class FX870PSim(HD61700Sim):
    """A program for the Casio FX-870P (--target fx870p) under the machine's own ROM, on vxsim
    (tools/vxsim.c): the area is made at 1CD0h as the loaders of pkforth do, the program is put
    there, and MODE110 runs it. r.lines is what it writes through the ROM, or, with screen = True,
    the 4 rows of the display; r.lcd its dots. setup: vxsim's commands (key, run...) to give while
    the program runs. The ROM images are not in the repository: rom_path() says where they are
    looked for."""
    name = "vxsim, FX-870P"
    target = "fx870p"
    pad = 0x18D3
    top = 0x7980                # the end of the area
    max_bin = top - 0x1CD0 - 256
    screen = False
    vx_model = None             # vxsim's --model, if it is not the target's name

    def __init__(self):
        if not self.available():
            raise ValueError("--target %s needs the machine's ROM: %s" % (self.target, self.rom_path()))
        build.ensure_vxsim()

    @staticmethod
    def rom_path():
        """fx870p in $CASIO_ROMS, or the repository's Casio-FX-870P/roms (not in git): the folder of
        rom0.bin, rom1.bin and charset.bin. The two machines have the same ROM."""
        env = os.environ.get("CASIO_ROMS")
        return os.path.join(env, "fx870p") if env else os.path.join(os.path.dirname(FORTH), "Casio-FX-870P", "roms")

    @classmethod
    def available(cls):
        return os.path.exists(os.path.join(cls.rom_path(), "rom1.bin"))

    def vxsim(self, commands):
        """vxsim's output for commands, given after ALL RESET, in BASIC mode"""
        start = ["hold reset", "run 500", "release", "run 1000", "key exe cls mode 1", "run 200"]
        p = subprocess.run([build.VXSIM, "--model", self.vx_model or self.target, self.rom_path()],
                           input="\n".join(start + commands) + "\n", capture_output=True, text=True, encoding="latin-1")
        if p.returncode:
            raise RuntimeError("vxsim: " + p.stdout[-500:] + p.stderr)
        return p.stdout.splitlines()

    def run(self, asm, dumps=(), setup=(), max_states=None):
        binf = self.assemble(asm)
        res = Run()
        res.size = os.path.getsize(binf)
        if res.size > self.max_bin:
            res.status = "too-large"
            return res
        shown = os.path.splitext(asm)[0] + ".txt"
        out = self.vxsim(["type clear 256,%d" % (self.top - 0x1CD0 + 512), "key exe", "run 200",
                          "poke 11895 " + "%02X %02X " % (self.top & 255, self.top >> 8) * 3,
                          "type clear 256", "key exe", "run 200", "key cls", "run 100",
                          "load 11CD0 " + binf, "type mode110(7376)", "watch 02AF1 " + shown, "hold exe", "wait 11CD0 1000",
                          "release", *setup, "return %d" % ((max_states or 2000000000) // 922), "watch 02AF1 off", "text", "lcd",
                          "regs", *("dump %X %X" % (0x10000 + a, n) for a, n in dumps)])
        for line in out:
            w = line.split()
            if not w:
                continue
            if w[0] == "reached":
                start = int(w[1].split("=")[1])
            elif line == "not reached":
                raise RuntimeError("vxsim: MODE110 did not reach the program")
            elif w[0] == "returned" or line.startswith("not returned"):
                res.status = "returned" if w[0] == "returned" else "timeout"
                res.states = int(w[-1].split("=")[1]) - start
            elif w[0] == "dump":
                res.dumps[int(w[1], 16) - 0x10000] = bytes.fromhex(w[2]) if len(w) > 2 else b""
            elif "beeps=" in line:
                res.beeps = int(line.rsplit("beeps=", 1)[1])
        rows = [l + "." for l in out if len(l) == 191 and set(l) <= set("#.")]
        res.lcd = [[sum((rows[y + b][x] == "#") << b for b in range(8)) for x in range(192)] for y in range(0, 32, 8)]
        if self.screen:
            res.lines = [l[3:-1] for l in out if l[1:3] == " |"]
        else:
            with open(shown, encoding="latin-1", newline="") as f:
                res.lines = f.read().replace("\r", "\n").split("\n")
        return res


class VX4Sim(FX870PSim):
    """the same for the VX-4 (--target vx4), with its 8 KB of RAM"""
    name = "vxsim, VX-4"
    target = "vx4"
    top = 0x2C80
    max_bin = top - 0x1CD0 - 256


class VX40KSim(FX870PSim):
    """the same for a VX-4 with Casio's 32 KB RP-33, 40 KB of RAM in all"""
    name = "vxsim, VX-4 with 40 KB"
    target = "vx4"
    vx_model = "vx4-40k"
    top = 0xA980
    max_bin = top - 0x1CD0 - 256


MACHINES = {"z80": Z80Sim, "ez80": EZ80Sim, "ti84ce": TI84CESim, "m68k": M68kSim, "ti92p": TI92PSim, "lh5801": LH5801Sim, "pc1500": PC1500Sim,
            "pc1500-a01": PC1500A01Sim, "pc1500-a03": PC1500A03Sim, "pc1500-a04": PC1500ROMSim, "6502": M6502Sim, "c64": C64Sim, "6809": M6809Sim,
            "8086": I86Sim, "8086-small": I86SmallSim, "80186": I186Sim, "80186-small": I186SmallSim, "dos": DosSim,
            "hd61700": HD61700Sim,
            "fx890p": FX890PSim, "z1gr": Z1GRSim,
            "fx870p": FX870PSim, "vx4": VX4Sim, "vx4-40k": VX40KSim}     # pkforth's own machines, by --target
                                # (the 8086's: its two levels and its two memory models)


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
    CPUS = {"z80": (16, False), "ez80": (24, False), "m68k": (32, True), "lh5801": (16, True), "6502": (16, False), "6809": (16, True), "8086": (16, False), "80186": (16, False), "hd61700": (16, False), "eval24": (24, False), "eval32": (32, True)}   # src/cpu.c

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
