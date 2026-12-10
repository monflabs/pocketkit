#!/usr/bin/env python3
"""Build the native tools of pocketkit's per-OS package for this computer.

    python3 pocketkit/scripts/build_native.py                 # all four
    python3 pocketkit/scripts/build_native.py pkforth rt850   # some of them

Writes pocketkit/npm/<platform>/bin/ (pkforth, rt850, z88dk-z80asm, g800 and g800config.en) and
pocketkit/npm/<platform>/LICENSES/. <platform> is darwin-universal, linux-x64, linux-arm64 or
win32-x64. Every download is pinned and checked against its SHA-256, and kept in pocketkit/build/.

- pkforth: compiled as pkforth/release.py compiles a release (universal on macOS, static on Linux,
  /MT with MSVC on Windows).
- rt850: Sharp-PC-G850VS/tools/rt850, with the same flags (and the CPI/CPD fix of rtbuild.py).
- z88dk-z80asm: z88dk v2.5, from its official macOS and Windows builds; built from its source on Linux.
- g800: maruhiro's source (the version the kit's docs use), with the same CPI/CPD fix as rt850 and
  SDL2 2.32.10 linked in statically: built from SDL2's source on macOS and Linux (cmake), and from
  SDL2's MinGW development package on Windows (g800 is built with MSYS2's MinGW gcc there, from
  $MINGW_BIN or C:\\msys64\\mingw64\\bin).

Needs: Python 3, a C compiler; for z80asm on Linux make, perl and g++; for g800 cmake (macOS,
Linux) or MSYS2's MinGW gcc (Windows); on Linux the X11 development headers SDL2 needs.
"""
import glob, hashlib, os, platform, shutil, subprocess, sys, tarfile, urllib.request, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
PKG = os.path.dirname(HERE)
REPO = os.path.dirname(PKG)
CACHE = os.path.join(PKG, "build", "downloads")
WORK = os.path.join(PKG, "build", "native")
sys.path.insert(0, os.path.join(REPO, "pkforth"))
sys.path.insert(0, os.path.join(REPO, "Sharp-PC-G850VS", "tools", "rt850"))
import build as cbuild    # noqa: E402  pkforth/build.py: compile() with any C compiler
import release            # noqa: E402  pkforth/release.py: release_flags(), system_tag()
import rtbuild            # noqa: E402  rt850's sources and its CPI/CPD fix

Z88DK = "https://github.com/z88dk/z88dk/releases/download/v2.5/"
DOWNLOADS = {
    "z88dk-osx": (Z88DK + "z88dk-osx-2.5.zip", "e865c3f4ae368bb2b9cbad393611f15c13a626798d58f4e6ce9dfb754582059d"),
    "z88dk-win32": (Z88DK + "z88dk-win32-2.5.zip", "7f3a1618d6abb0ae8933833f5db88712c56d3caac85474b14fdc152296a045a7"),
    "z88dk-src": (Z88DK + "z88dk-src-2.5.tgz", "2f82eb4f71d27528f3b1902046bac2f77e7326b4a2d836febe284d32a4ec31f9"),
    "g800-src": ("http://ver0.sakura.ne.jp/pc/g800src_20250727.tgz", "e84838e825efa0b9a7e37fec01731429276ff87b494252b575435337405616bf"),
    "sdl2-src": ("https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz",
                 "5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"),
    "sdl2-mingw": ("https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.tar.gz",
                   "83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2"),
}
EXE = ".exe" if os.name == "nt" else ""


def plat():
    tag = release.system_tag()
    return {"macos-universal": "darwin-universal", "linux-x86_64": "linux-x64", "linux-arm64": "linux-arm64",
            "windows-x64": "win32-x64"}.get(tag) or sys.exit("no pocketkit package for " + tag)


OUT = os.path.join(PKG, "npm", plat())
BIN = os.path.join(OUT, "bin")
LIC = os.path.join(OUT, "LICENSES")


def run(cmd, **kw):
    print("  $", " ".join(cmd) if isinstance(cmd, list) else cmd, flush=True)
    subprocess.run(cmd, check=True, **kw)


def fetch(key):
    url, digest = DOWNLOADS[key]
    os.makedirs(CACHE, exist_ok=True)
    path = os.path.join(CACHE, url.rsplit("/", 1)[1])
    if not os.path.exists(path) or hashlib.sha256(open(path, "rb").read()).hexdigest() != digest:
        print("  downloading", url, flush=True)
        with urllib.request.urlopen(url, timeout=300) as r:
            data = r.read()
        if hashlib.sha256(data).hexdigest() != digest:
            sys.exit("%s: SHA-256 mismatch" % url)
        open(path, "wb").write(data)
    return path


def untar(archive, dest):
    shutil.rmtree(dest, ignore_errors=True)
    os.makedirs(dest)
    with tarfile.open(archive) as t:
        if hasattr(tarfile, "data_filter"):
            def safe(member, path):
                # Some Python versions (3.10's backport) refuse a relative link that stays inside the archive,
                # such as SDL2's android-project-ant/src: skip links the filter refuses (none is used here).
                try:
                    return tarfile.data_filter(member, path)
                except tarfile.LinkOutsideDestinationError:
                    print("  skipped link " + member.name)
                    return None
            t.extractall(dest, filter=safe)
        else:
            t.extractall(dest)
    return dest


def flags():
    return release.release_flags(release.system_tag())


def macos():
    return sys.platform == "darwin"


def check_universal(path):
    if macos():
        archs = subprocess.run(["lipo", "-archs", path], capture_output=True, text=True).stdout.split()
        if sorted(archs) != ["arm64", "x86_64"]:
            sys.exit("%s is not universal: %s" % (path, archs))


def licence(name, text_or_path):
    os.makedirs(LIC, exist_ok=True)
    data = open(text_or_path, "rb").read() if os.path.exists(text_or_path) else text_or_path.encode()
    open(os.path.join(LIC, name), "wb").write(data)


# ---------------------------------------------------------------- pkforth and rt850

def build_pkforth():
    cbuild.ensure_pkforth()                              # generates src/embedded.c
    srcs = [s for s in cbuild.files("src/*.c") + cbuild.files("src/*/*.c") if not s.endswith("embedded.c")]
    extra, env = flags()
    prog = cbuild.compile(os.path.join(BIN, "pkforth"), srcs + [cbuild.EMBEDDED],
                          includes=[os.path.join(REPO, "pkforth", "src")], extra=extra, env_extra=env)
    check_universal(prog)
    licence("pkforth.txt", os.path.join(REPO, "pkforth", "LICENSE.txt"))


def build_rt850():
    extra, env = flags()
    srcs = [os.path.join(rtbuild.HERE, "rt850.c"), rtbuild.z80fix()]
    prog = cbuild.compile(os.path.join(BIN, "rt850"), srcs, includes=[rtbuild.G800], defines=rtbuild.DEFINES,
                          std="gnu99", warnings=False, extra=extra + rtbuild.cflags(), env_extra=env)
    check_universal(prog)
    licence("rt850.txt", os.path.join(REPO, "LICENSE"))
    licence("g800-z80-core.txt", os.path.join(rtbuild.HERE, "g800", "LICENSE.txt"))


# ---------------------------------------------------------------- z80asm

def from_zip(archive, suffix, dest):
    with zipfile.ZipFile(archive) as z:
        names = [n for n in z.namelist() if n.replace("\\", "/").endswith(suffix)]
        if not names:
            sys.exit("%s has no %s" % (archive, suffix))
        open(dest, "wb").write(z.read(names[0]))
    os.chmod(dest, 0o755)


def build_z80asm():
    dest = os.path.join(BIN, "z88dk-z80asm" + EXE)
    src = untar(fetch("z88dk-src"), os.path.join(WORK, "z88dk-src"))      # also for its LICENSE files
    top = glob.glob(os.path.join(src, "*", "src", "z80asm"))[0]
    if macos():
        from_zip(fetch("z88dk-osx"), "bin/z88dk-z80asm", dest)
        check_universal(dest)
    elif os.name == "nt":
        from_zip(fetch("z88dk-win32"), "bin/z88dk-z80asm.exe", dest)
        strip = os.path.join(os.environ.get("MINGW_BIN") or r"C:\msys64\mingw64\bin", "strip.exe")
        if os.path.exists(strip):
            run([strip, dest])                     # z88dk's build keeps its symbols: 40 MB, 9 MB without
    else:
        # z80asm alone: its Makefile builds the program; the C++ runtime is linked in so the
        # binary runs on other Linux systems
        run(["make", "-C", top, "-j4", "z88dk-z80asm", "CXX=g++ -static-libstdc++ -static-libgcc"])
        shutil.copy(os.path.join(top, "z88dk-z80asm"), dest)
        run(["strip", dest])                                               # its Makefile keeps -ggdb
    licence("z88dk-z80asm.txt", os.path.join(top, "LICENSE"))
    r = subprocess.run([dest], capture_output=True, text=True)
    if "Z80 Macro Assembler" not in r.stdout + r.stderr:
        sys.exit("z88dk-z80asm does not run: " + (r.stdout + r.stderr)[:300])


# ---------------------------------------------------------------- g800

SDL_LICENCE = """SDL2 2.32.10 (https://www.libsdl.org), linked into g800:

Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied warranty. In no event will the
authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not claim that you wrote the
   original software. If you use this software in a product, an acknowledgment in the product
   documentation would be appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be misrepresented as
   being the original software.
3. This notice may not be removed or altered from any source distribution.
"""


def sdl2_static():
    """Build SDL2 as a static library (macOS universal, or Linux); returns its install prefix."""
    prefix = os.path.join(WORK, "sdl2")
    if os.path.exists(os.path.join(prefix, "bin", "sdl2-config")):
        return prefix
    src = glob.glob(os.path.join(untar(fetch("sdl2-src"), os.path.join(WORK, "sdl2-src")), "SDL2-*"))[0]
    bdir = os.path.join(WORK, "sdl2-build")
    shutil.rmtree(bdir, ignore_errors=True)
    cfg = ["cmake", "-S", src, "-B", bdir, "-DCMAKE_BUILD_TYPE=Release", "-DSDL_SHARED=OFF", "-DSDL_STATIC=ON",
           "-DSDL_TEST=OFF", "-DCMAKE_INSTALL_PREFIX=" + prefix, "-DCMAKE_POSITION_INDEPENDENT_CODE=ON"]
    if macos():
        cfg += ["-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64", "-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0"]
    run(cfg)
    run(["cmake", "--build", bdir, "--config", "Release", "-j8"])
    run(["cmake", "--install", bdir])
    return prefix


def g800_sources():
    src = os.path.join(untar(fetch("g800-src"), os.path.join(WORK, "g800-src")), "g800")
    z80 = os.path.join(src, "z80.c")                       # the CPI/CPD fix, as for rt850
    data = open(z80, "rb").read()
    fixed = data.replace(rtbuild.CP_FLAGS_G800, rtbuild.CP_FLAGS_Z80)
    if fixed.count(rtbuild.CP_FLAGS_Z80) != 4:
        sys.exit("g800's z80.c: the CPI/CPD fix did not apply")
    open(z80, "wb").write(fixed)
    return src


G800_OBJS = ["g800", "z80", "z80disasm", "z80prof", "SDL_hex", "conf", "io", "iocs", "sio", "sound", "lcd", "util",
             "menu", "monitor", "basic", "init", "depend", "sdlxpm"]


def build_g800():
    src = g800_sources()
    dest = os.path.join(BIN, "g800" + EXE)
    # g800 is older C: C23 (GCC 15's default) reads its "int (*)()" as a function without
    # arguments, and recent compilers make its old-style "return x;" in void functions and its
    # missing consts (uint8 ** for const uint8 **) errors
    cdefs = ["-DZ80_USE_SDL", "-DZ80_TRACE", "-DZ80_PROF", "-O2", "-w", "-std=gnu17", "-Wno-return-mismatch",
             "-Wno-error=incompatible-pointer-types"]
    if os.name == "nt":
        # MinGW gcc (MSYS2) and SDL2's MinGW development package, linked statically
        sdl = glob.glob(os.path.join(untar(fetch("sdl2-mingw"), os.path.join(WORK, "sdl2-mingw")), "SDL2-*", "x86_64-w64-mingw32"))[0]
        inc = ["-I" + os.path.join(sdl, "include", "SDL2"), "-Dmain=SDL_main"]
        # MinGW's own tools, not the PATH's first compiler (pkforth and rt850 are built with MSVC)
        mingw = os.environ.get("MINGW_BIN") or r"C:\msys64\mingw64\bin"
        tool = lambda t: os.path.join(mingw, t + ".exe") if os.path.exists(os.path.join(mingw, t + ".exe")) else t
        env = dict(os.environ, PATH=mingw + os.pathsep + os.environ.get("PATH", ""))
        run([tool("windres"), os.path.join(src, "resource.rc"), "-o", os.path.join(src, "resource.o")], cwd=src, env=env)
        objs = [os.path.join(src, o + ".c") for o in G800_OBJS] + [os.path.join(src, "resource.o")]
        libs = ["-L" + os.path.join(sdl, "lib"), "-static", "-lmingw32", "-lSDL2main", "-lSDL2", "-mwindows",
                "-lm", "-ldinput8", "-ldxguid", "-ldxerr8", "-luser32", "-lgdi32", "-lwinmm", "-limm32", "-lole32",
                "-loleaut32", "-lshell32", "-lsetupapi", "-lversion", "-luuid", "-s"]
        run([tool("gcc"), "-o", dest] + cdefs + inc + objs + libs, cwd=src, env=env)
    else:
        prefix = sdl2_static()
        cfg = os.path.join(prefix, "bin", "sdl2-config")
        cflags = subprocess.run(["sh", cfg, "--cflags"], capture_output=True, text=True, check=True).stdout.split()
        libs = subprocess.run(["sh", cfg, "--static-libs"], capture_output=True, text=True, check=True).stdout.split()
        arch = ["-arch", "arm64", "-arch", "x86_64", "-mmacosx-version-min=11.0"] if macos() else []
        cc = "clang" if macos() else "gcc"
        cdefs += ["-Dmemicmp=strncasecmp", "-include", "strings.h"]      # memicmp is Windows-only
        run([cc, "-o", dest] + arch + cdefs + cflags + [os.path.join(src, o + ".c") for o in G800_OBJS] + libs
            + ([] if macos() else ["-s"]), cwd=src)
        check_universal(dest)
    shutil.copy(os.path.join(src, "g800config.en"), os.path.join(BIN, "g800config.en"))
    manual = open(os.path.join(src, "doc", "manual.txt"), "rb").read().decode("utf-8", "replace")
    start = manual.find("Copyright (c) 2005")
    end = manual.find("(日本語訳", start)
    licence("g800.txt", "g800, by maruhiro (http://ver0.sakura.ne.jp/pc/), source g800src_20250727.tgz, with\n"
            "the CPI/CPD flag fix described in Sharp-PC-G850VS/tools/rt850/README.md:\n\n"
            + manual[start:end].strip() + "\n")
    licence("SDL2.txt", SDL_LICENCE)


STEPS = {"pkforth": build_pkforth, "rt850": build_rt850, "z80asm": build_z80asm, "g800": build_g800}


def main():
    want = sys.argv[1:] or list(STEPS)
    os.makedirs(BIN, exist_ok=True)
    for name in want:
        if name not in STEPS:
            sys.exit("unknown tool %s: one of %s" % (name, " ".join(STEPS)))
        print("== %s for %s" % (name, plat()), flush=True)
        STEPS[name]()
    print("built into", os.path.relpath(BIN))


if __name__ == "__main__":
    main()
