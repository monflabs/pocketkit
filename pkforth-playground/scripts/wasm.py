#!/usr/bin/env python3
"""Build pkforth and its simulators as WebAssembly, into public/wasm/ (not committed).

    python3 scripts/wasm.py             # what is out of date
    python3 scripts/wasm.py --all       # everything

Needs Emscripten: emcc on the PATH, or its SDK in $EMSDK or ~/tools/emsdk. The sources are
those of the native tools, in ../pkforth/, whose build.py makes the generated ones first with
the C compiler. Each program NAME becomes NAME.mjs, an ES module whose default export makes an
instance, and NAME.wasm:

    pkforth     the compiler: its main() with arguments, on files in memory
    z80sim...   a simulator: the functions of pkforth/tools/simapi.h
"""
import os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "public", "wasm")
PKFORTH = os.path.join(os.path.dirname(os.path.dirname(HERE)), "pkforth")
sys.path.insert(0, PKFORTH)
import build  # noqa: E402

COMMON = ["-O2", "-sMODULARIZE=1", "-sEXPORT_ES6=1", "-sENVIRONMENT=web,worker,node", "-sSTRICT=1"]

COMPILER = ["-sINVOKE_RUN=0", "-sEXIT_RUNTIME=1", "-sFORCE_FILESYSTEM=1", "-sSUPPORT_LONGJMP=wasm",
            "-sSTACK_SIZE=4MB", "-sALLOW_MEMORY_GROWTH=1", "-sMAXIMUM_MEMORY=256MB",
            "-sEXPORTED_RUNTIME_METHODS=FS,callMain", "-sINCOMING_MODULE_JS_API=instantiateWasm,print,printErr"]

SIMULATOR = ["-DSIM_LIBRARY", "--no-entry", "-sFILESYSTEM=0", "-sALLOW_MEMORY_GROWTH=1",
             "-sEXPORTED_FUNCTIONS=" + ",".join("_" + f for f in (
                 "sim_load", "sim_run", "sim_cycles", "sim_message", "sim_key", "sim_output_size", "sim_output", "malloc")),
             "-sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString", "-sINCOMING_MODULE_JS_API=instantiateWasm"]

# name: (sources, options, the files it depends on besides its sources)
PROGRAMS = {
    "pkforth": (["src/*.c", "src/*/*.c"], ["-std=c99", "-Isrc", *COMPILER], ["src/*.h", "src/*/*.h"]),
    "z80sim": (["tools/z80sim.c"], ["-std=c99", *SIMULATOR], ["tools/simapi.h"]),
}


def emcc():
    """(command, environment) of Emscripten's compiler"""
    found = shutil.which("emcc")
    if found:
        return found, None
    for sdk in (os.environ.get("EMSDK"), os.path.expanduser("~/tools/emsdk")):
        if not sdk:
            continue
        path = os.path.join(sdk, "upstream", "emscripten")
        found = shutil.which("emcc", path=path)
        if found:
            return found, dict(os.environ, EM_CONFIG=os.path.join(sdk, ".emscripten"))
    sys.exit("Emscripten not found: put emcc on the PATH, or set EMSDK to its SDK's folder")


def make(name, always):
    patterns, options, depends = PROGRAMS[name]
    sources = [f for p in patterns for f in build.files(p)]
    out = os.path.join(OUT, name + ".mjs")
    if not always and not build.stale(out, sources + [f for p in depends for f in build.files(p)] + [os.path.abspath(__file__)]):
        return
    cc, env = emcc()
    cmd = [cc, *COMMON, *options, *[os.path.relpath(s, PKFORTH) for s in sources], "-o", out]
    r = subprocess.run(cmd, cwd=PKFORTH, env=env, capture_output=True, text=True)
    if r.returncode or r.stderr.strip():
        print(r.stderr, file=sys.stderr)
    if r.returncode:
        raise RuntimeError("emcc failed for " + name)
    print("%s: %d KB" % (name, os.path.getsize(out[:-4] + ".wasm") // 1024))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    build.ensure_pkforth()                  # makes src/embedded.c
    with ThreadPoolExecutor() as pool:
        list(pool.map(lambda n: make(n, "--all" in sys.argv), PROGRAMS))
