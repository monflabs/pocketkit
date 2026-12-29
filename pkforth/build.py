#!/usr/bin/env python3
"""Build pkforth and its test emulator with any C compiler, on macOS, Linux or Windows.

    python3 pkforth/build.py            # pkforth and the emulators (only what is out of date)
    python3 pkforth/build.py clean

The Makefile does the same on systems that have make; this script needs only Python and a
C compiler: $CC if set, else cc, gcc, clang or cl on the PATH. On Windows, if there is
none, it finds Visual Studio's C compiler itself (vswhere and vcvars64.bat), so a normal
command prompt works. The test scripts call ensure_pkforth() and ensure_z80sim(), and the
others for the other emulators (ez80sim, m68ksim, lh5801sim, m6502sim, m6809sim, i86sim, z1sim, hd61700sim, vxsim).

Also used by Sharp-PC-G850VS/ to build rt850: compile(out, sources, ...).
"""
import glob, os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WINDOWS = os.name == "nt"


def exe(path):
    """The file name of a program: path.exe on Windows."""
    return path + ".exe" if WINDOWS and not path.endswith(".exe") else path


PKFORTH = exe(os.path.join(HERE, "pkforth"))
EMBED = exe(os.path.join(HERE, "tools", "embed"))
Z80SIM = exe(os.path.join(HERE, "tools", "z80sim"))
EZ80SIM = exe(os.path.join(HERE, "tools", "ez80sim"))
M68KSIM = exe(os.path.join(HERE, "tools", "m68ksim"))
LH5801SIM = exe(os.path.join(HERE, "tools", "lh5801sim"))
M6502SIM = exe(os.path.join(HERE, "tools", "m6502sim"))
M6809SIM = exe(os.path.join(HERE, "tools", "m6809sim"))
HD61700SIM = exe(os.path.join(HERE, "tools", "hd61700sim"))
I86SIM = exe(os.path.join(HERE, "tools", "i86sim"))
VXSIM = exe(os.path.join(HERE, "tools", "vxsim"))
Z1SIM = exe(os.path.join(HERE, "tools", "z1sim"))
MUSASHI = os.path.join(HERE, "tools", "ext", "musashi")
EMBEDDED = os.path.join(HERE, "src", "embedded.c")

_cc = None


def msvc_env():
    """The environment of Visual Studio's x64 C compiler (vcvars64.bat), or None."""
    vswhere = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                           "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if not os.path.exists(vswhere):
        return None
    r = subprocess.run([vswhere, "-latest", "-products", "*", "-requires",
                        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                       capture_output=True, text=True)
    vcvars = os.path.join(r.stdout.strip(), "VC", "Auxiliary", "Build", "vcvars64.bat")
    if not r.stdout.strip() or not os.path.exists(vcvars):
        return None
    r = subprocess.run('"%s" >nul && set' % vcvars, shell=True, capture_output=True, text=True)
    env = {}
    for line in r.stdout.splitlines():
        k, eq, v = line.partition("=")
        if eq:
            env[k] = v
    return env if "PATH" in {k.upper() for k in env} else None


def compiler():
    """(command, is MSVC's cl, environment) of the C compiler."""
    global _cc
    if _cc is None:
        names = [os.environ["CC"]] if os.environ.get("CC") else ["cc", "gcc", "clang", "cl"]
        for n in names:
            path = shutil.which(n.split()[0])
            if path:
                _cc = (n.split(), os.path.basename(path).lower() in ("cl", "cl.exe"), None)
                break
        else:
            env = msvc_env() if WINDOWS else None
            if not env:
                sys.exit("no C compiler found: install gcc, clang or Visual Studio's C++ build tools, or set CC")
            path = next((v for k, v in env.items() if k.upper() == "PATH"), "")
            _cc = ([shutil.which("cl", path=path) or "cl"], True, env)
    return _cc


def compile(out, sources, includes=(), defines=(), std="c99", warnings=True, extra=(), env_extra=None, libs=(), cxx=False,
            optimize=True):
    """Compile and link sources into the program out (give it without .exe). extra: more
    compiler flags; env_extra: more environment variables (release.py uses both); libs:
    libraries to link, as -lNAME (not for MSVC, which links its C library whole). cxx: the
    sources are C++ that needs nothing of the C++ library (no exceptions, no RTTI), built by
    the same compiler. optimize: False for code that a compiler's optimiser gets wrong."""
    out = exe(out)
    cc, msvc, env = compiler()
    tmp = tempfile.mkdtemp()
    try:
        if msvc:
            args = cc + ["/nologo", "/O2" if optimize else "/Od", "/std:c++17" if cxx else "/std:c11", "/W3" if warnings else "/w", "/utf-8",
                         "/D_CRT_SECURE_NO_WARNINGS", "/Fe" + out, "/Fo" + tmp + os.sep]
            args += ["/I" + i for i in includes] + ["/D" + d for d in defines] + list(sources)
        else:
            args = cc + (["-x", "c++", "-std=c++11", "-fno-exceptions", "-fno-rtti"] if cxx else ["-std=" + std]) + ["-O2" if optimize else "-O0"]
            args += ["-Wall", "-Wextra", "-pedantic"] if warnings else ["-w"]
            args += ["-I" + i for i in includes] + ["-D" + d for d in defines] + ["-o", out] + list(sources) + list(libs)
        args[len(cc):len(cc)] = list(extra)
        if env_extra:
            env = dict(env or os.environ, **env_extra)
        r = subprocess.run(args, capture_output=True, text=True, errors="replace", env=env, cwd=tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if r.returncode:
        sys.exit("compiling %s failed:\n%s\n%s%s" % (os.path.basename(out), " ".join(args), r.stdout, r.stderr))
    msgs = r.stderr.strip() if not msvc else "\n".join(l for l in r.stdout.splitlines() if "warning" in l)
    if warnings and msgs:                       # show warnings: another compiler may see more
        print("%s: compiler warnings:\n%s" % (os.path.basename(out), msgs), file=sys.stderr)
    return out


def stale(out, inputs):
    return not os.path.exists(out) or any(os.path.getmtime(i) > os.path.getmtime(out) for i in inputs)


def files(pattern):
    return sorted(glob.glob(os.path.join(HERE, pattern)))


def ensure_pkforth():
    # every processor's and machine's runtime modules and preludes; embed groups them by folder
    embeds = files("rt/*/*.asm") + files("rt/*/targets/*/*.asm") + files("rt/*/playground/*.asm") + files("lib/*.fs") + files("lib/float/*.fs") + files("lib/targets/*/*.fs") + files("lib/playground/*.fs")
    if stale(EMBED, files("tools/embed.c")):
        compile(os.path.join(HERE, "tools", "embed"), files("tools/embed.c"))
    # a new or removed file changes the list: kept next to embedded.c to notice it
    listing = "\n".join(os.path.relpath(f, HERE).replace(os.sep, "/") for f in embeds)
    listed = EMBEDDED + ".files"
    if stale(EMBEDDED, [EMBED] + embeds) or not os.path.exists(listed) or open(listed).read() != listing:
        subprocess.run([EMBED, EMBEDDED] + [os.path.relpath(f, HERE) for f in embeds], check=True, cwd=HERE)
        open(listed, "w", newline="\n").write(listing)
    srcs = [s for s in files("src/*.c") + files("src/*/*.c") if not s.endswith("embedded.c")] + [EMBEDDED]
    if stale(PKFORTH, srcs + files("src/*.h") + files("src/*/*.h")):
        compile(os.path.join(HERE, "pkforth"), srcs, includes=[os.path.join(HERE, "src")])
    return PKFORTH


def ensure_z80sim():
    if stale(Z80SIM, files("tools/z80sim.c") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "z80sim"), files("tools/z80sim.c"))
    return Z80SIM


def ensure_ez80sim():
    if stale(EZ80SIM, files("tools/ez80sim.c") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "ez80sim"), files("tools/ez80sim.c"))
    return EZ80SIM


def ensure_m68ksim():
    """tools/m68ksim: Musashi's 68000 (tools/ext/musashi/, unchanged), whose opcode tables
    m68kmake writes first, into build/musashi/"""
    srcs = files("tools/m68ksim.c") + files("tools/simapi.h") + files("tools/m68ksim_conf.h") + files("tools/ext/musashi/*.[ch]") + files("tools/ext/musashi/softfloat/*") + files("build.py")
    if stale(M68KSIM, srcs):
        gen = os.path.join(HERE, "build", "musashi")
        os.makedirs(gen, exist_ok=True)
        # not optimised: MSVC 19.44's /O2 drops bit 14 of every opcode's mask and match in
        # m68kmake's populate_table(), and the 68000 then crashes in m68k_init()
        make = compile(os.path.join(gen, "m68kmake"), [os.path.join(MUSASHI, "m68kmake.c")], warnings=False, optimize=False)
        subprocess.run([make, gen, os.path.join(MUSASHI, "m68k_in.c")], check=True, capture_output=True)
        compile(os.path.join(HERE, "tools", "m68ksim"),
                files("tools/m68ksim.c") + [os.path.join(MUSASHI, "m68kcpu.c"), os.path.join(gen, "m68kops.c"),
                                            os.path.join(MUSASHI, "softfloat", "softfloat.c")],
                includes=[os.path.join(HERE, "tools"), MUSASHI, gen], defines=['MUSASHI_CNF="m68ksim_conf.h"'],
                warnings=False, libs=["-lm"])
    return M68KSIM


def ensure_lh5801sim():
    """tools/lh5801sim: MAME's LH5801 core (tools/ext/mame-lh5801/5801tbl.hxx, unchanged), C++"""
    srcs = files("tools/lh5801sim.cpp") + files("tools/simapi.h") + files("tools/ext/mame-lh5801/*.hxx")
    if stale(LH5801SIM, srcs):
        compile(os.path.join(HERE, "tools", "lh5801sim"), files("tools/lh5801sim.cpp"),
                includes=[os.path.join(HERE, "tools", "ext", "mame-lh5801")], warnings=False, cxx=True)
    return LH5801SIM


def ensure_m6502sim():
    """tools/m6502sim: pkforth's own NMOS 6502, in C"""
    if stale(M6502SIM, files("tools/m6502sim.c") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "m6502sim"), files("tools/m6502sim.c"))
    return M6502SIM


def ensure_m6809sim():
    """tools/m6809sim: pkforth's own 6809, in C"""
    if stale(M6809SIM, files("tools/m6809sim.c") + files("tools/m6809core.h") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "m6809sim"), files("tools/m6809sim.c"))
    return M6809SIM


def ensure_i86sim():
    """tools/i86sim: pkforth's own 8086 and 80186, in C"""
    if stale(I86SIM, files("tools/i86sim.c") + files("tools/i86core.h") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "i86sim"), files("tools/i86sim.c"))
    return I86SIM


def ensure_z1sim():
    """tools/z1sim: Casio's Z-1 family (FX-890P, Z-1GR) on i86sim's 80186, in C"""
    if stale(Z1SIM, files("tools/z1sim.c") + files("tools/i86core.h")):
        compile(os.path.join(HERE, "tools", "z1sim"), files("tools/z1sim.c"))
    return Z1SIM


def ensure_hd61700sim():
    """tools/hd61700sim: pkforth's own HD61700, in C"""
    if stale(HD61700SIM, files("tools/hd61700sim.c") + files("tools/hd61700core.h") + files("tools/simapi.h")):
        compile(os.path.join(HERE, "tools", "hd61700sim"), files("tools/hd61700sim.c"))
    return HD61700SIM


def ensure_vxsim():
    """tools/vxsim: Casio's FX-870P and VX-4 on the same HD61700, in C"""
    if stale(VXSIM, files("tools/vxsim.c") + files("tools/hd61700core.h")):
        compile(os.path.join(HERE, "tools", "vxsim"), files("tools/vxsim.c"))
    return VXSIM


def clean():
    for f in (PKFORTH, EMBED, Z80SIM, EZ80SIM, M68KSIM, LH5801SIM, M6502SIM, M6809SIM, I86SIM, Z1SIM, HD61700SIM, VXSIM, EMBEDDED, EMBEDDED + ".files"):
        if os.path.exists(f):
            os.remove(f)


if __name__ == "__main__":
    if sys.argv[1:] == ["clean"]:
        clean()
    else:
        ensure_pkforth()
        ensure_z80sim()
        ensure_ez80sim()
        ensure_m68ksim()
        ensure_lh5801sim()
        ensure_m6502sim()
        ensure_m6809sim()
        ensure_i86sim()
        ensure_z1sim()
        ensure_hd61700sim()
        ensure_vxsim()
