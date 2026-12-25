#!/usr/bin/env python3
"""Pick an example of the kit and run it in the g800 emulator, which has a window and a keyboard.
Run it from the Sharp-PC-G850VS/ folder, like the kit's other commands:

    python3 tools/play.py              # list the examples and ask which one
    python3 tools/play.py mandel       # an example by name (or the start of it)
    python3 tools/play.py ex_hello     # an assembly example
    python3 tools/play.py my.fs        # any Forth or assembly file (a path)
    python3 tools/play.py --list       # only the list
    python3 tools/play.py mandel --no-run   # prepare build/play/ without starting g800

A Forth file (.fs) is compiled and assembled by pkforth (--target g850), an assembly file (.asm)
assembled with z88dk. The program is put at 0100h in the memory of a booted PC-G850VS with MON USER3FFF
done, and g800 starts with that memory. In g800:
  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N, to keep the memory: Y erases the program
     (then close g800 and run play.py again).
  2. Type MON and RETURN, then G100 and RETURN: the program runs.
G100 runs it again after it ends. F9 is BREAK, Home is CLS, F4 is g800's menu.

../docs/g850/tools.md explains it all ("Running any example in g800"), and how to install g800
(maruhiro's emulator).
The script looks for it in ~/tools/g800/g800/, or where --g800 PATH or $G800_EXE says ($G800 is
rtbuild.py's: the folder of g800's source). It writes its
own g800 settings in build/play/ (the model, this kit's ROM image, F9 for BREAK), so ~/.g800config
is neither needed nor changed; the memory g800 saves when it quits goes there too.
"""
import glob, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))      # Sharp-PC-G850VS/
sys.path.insert(0, os.path.join(ROOT, "forth"))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import rt850machine as rm  # noqa: E402
import examples  # noqa: E402
import g850build  # noqa: E402
import runex  # noqa: E402

USER_END = examples.USER_END            # MON USER3FFF
STACKS = 512                            # pkforth's stacks, at the end of the USER area
PLAY = os.path.join(ROOT, "build", "play")
EXE = ".exe" if os.name == "nt" else ""


def find_examples():
    forth = sorted(glob.glob(os.path.join(ROOT, "examples", "forth", "*.fs")))
    asm = sorted(glob.glob(os.path.join(ROOT, "examples", "asm", "*.asm")))
    return forth, asm


def summary(path):
    """The first line of the file's header comment, without its program name."""
    for line in open(path, encoding="utf-8"):
        m = re.match(r"\s*(\\|;)\s*(.*\S)", line)
        if m and not m.group(2).startswith("@"):
            text = m.group(2)
            return re.sub(r"^[A-Z0-9_]+:\s*", "", text) if path.endswith(".fs") else text
    return ""


def name(path):
    return os.path.splitext(os.path.basename(path))[0]


def show_list(forth, asm):
    print("Forth applications (examples/forth/):")
    for i, p in enumerate(forth, 1):
        text = summary(p)
        if len(text) > 58:
            text = text[:57].rsplit(" ", 1)[0] + "..."
        print("  %2d  %-9s %s" % (i, name(p), text))
    print("\nAssembly examples (examples/asm/, %d of them; see examples/asm/README.md): give a name," % len(asm))
    print("such as ex_hello or exd_, or a path to any .fs or .asm file.")


def choose(arg, forth, asm):
    if os.path.isfile(arg):
        return os.path.abspath(arg)
    if arg.isdigit() and 1 <= int(arg) <= len(forth):
        return forth[int(arg) - 1]
    for group in (forth, asm):
        exact = [p for p in group if name(p).lower() == arg.lower()]
        if exact:
            return exact[0]
        start = [p for p in group if name(p).lower().startswith(arg.lower())]
        if len(start) == 1:
            return start[0]
        if len(start) > 1:
            sys.exit("%r could be: %s" % (arg, " ".join(name(p) for p in start[:20])))
    sys.exit("no example %r (python3 %s --list)" % (arg, os.path.relpath(__file__)))


def build(path):
    """The program's bytes, to load at 0100h."""
    os.makedirs(PLAY, exist_ok=True)
    if path.endswith(".fs"):
        rm.machine.build.ensure_pkforth()
        binf = os.path.join(PLAY, name(path) + ".bin")
        r = subprocess.run([rm.machine.PKFORTH, "--target", "g850", *g850build.source_options(path), path, "-o", binf],
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit("pkforth failed:\n" + r.stderr)
        path = binf                     # (in PLAY: a Forth program, with its stacks)
        data = open(binf, "rb").read()
    else:
        data = open(runex.assemble(path), "rb").read()
    end = 0x100 + len(data)
    room = USER_END + 1 - (STACKS if path.startswith(PLAY) else 0)
    if end > room:
        sys.exit("%s is %d bytes: it does not fit in the USER area 0100h-%04Xh with its stacks"
                 % (name(path), len(data), USER_END))
    return data


def ram_image(program):
    """g800's RAM file: Intel HEX of 0040h-7FFFh, from the booted machine with USER3FFF done."""
    rm.rtbuild.ensure_rt850()
    rm.rtbuild.ensure_snapshots()
    ram = bytearray(open(examples.user_snapshot(USER_END), "rb").read()[:0x8000])
    ram[0x7964] = 0                     # as rt850machine: no "ALL RESET" blink from the cold boot
    ram[0x100:0x100 + len(program)] = program
    path = os.path.join(PLAY, "g800user.txt")
    with open(path, "w", newline="") as f:
        f.write(g850build.ihex(bytes(ram[0x40:]), 0x40))
    return path


def g800_path(args):
    if "--g800" in args:
        return args[args.index("--g800") + 1]
    return os.environ.get("G800_EXE") or os.path.expanduser("~/tools/g800/g800/g800" + EXE)


def setting_path(p):
    """g800 keeps each setting in 128 bytes (conf.h: char value[128]): a longer path is cut, and g800
    then starts with an empty memory, without an error. g800 runs in build/play, so a path relative
    to it is used when it is shorter."""
    rel = os.path.relpath(p, PLAY)
    best = rel if len(rel) < len(p) else p
    if len(best.encode()) > 127:
        sys.exit("g800 cannot use this path, longer than 127 bytes: %s\nMove the kit to a shorter path." % best)
    return best


def settings(g800, ram):
    """build/play/.g800config: g800's English settings with this kit's model, ROM and RAM file.
    g800 reads ./.g800config before ~/.g800config, and it starts in build/play."""
    src = os.path.join(os.path.dirname(g800), "g800config.en")
    if not os.path.exists(src):
        sys.exit("g800config.en is not next to g800 (%s): is it g800's build folder?" % src)
    text = open(src, encoding="utf-8", errors="replace").read()
    for key, value in (("machine", "PC-G850VS"), ("rom_dir", setting_path(os.path.join(ROOT, "roms"))),
                       ("ram_path", setting_path(ram)), ("on", "f9")):
        text, n = re.subn(r"(?m)^%s\t.*$" % key, lambda m: "%s\t%s" % (key, value), text)
        if not n:
            text += "%s\t%s\n" % (key, value)
    open(os.path.join(PLAY, ".g800config"), "w", encoding="utf-8").write(text)


def main():
    args = sys.argv[1:]
    forth, asm = find_examples()
    words = [a for i, a in enumerate(args) if not a.startswith("--") and (i == 0 or args[i - 1] != "--g800")]
    if "--list" in args:
        show_list(forth, asm)
        return
    if not words:
        show_list(forth, asm)
        words = [input("\nWhich one (number or name)? ").strip()]
        if not words[0]:
            return
    path = choose(words[0], forth, asm)
    g800 = g800_path(args)
    run = "--no-run" not in args
    if not os.path.exists(g800) and run:
        sys.exit("g800 is not at %s: install it (../docs/g850/tools.md, g800 section), "
                 "or give its path with --g800 PATH" % g800)

    program = build(path)
    ram = ram_image(program)
    if os.path.exists(g800):
        settings(g800, ram)
    else:
        print("(g800 is not at %s, so build/play/.g800config was not written.)" % g800)
    print("%s: %d bytes at 0100h-%04Xh, in a PC-G850VS with MON USER3FFF done."
          % (name(path), len(program), 0xFF + len(program)))
    if path.endswith(".asm"):
        print("(The assembly examples are short tests for the guide; many leave their result in"
              " memory at 1F00h rather than on the screen: see the comment at the top of the file.)")
    print("In g800:\n"
          "  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N: Y erases the program.\n"
          "  2. Type MON and RETURN, then G100 and RETURN.\n"
          "G100 runs it again. F9 is BREAK, Home is CLS. Close the window to quit.")
    if run:
        subprocess.run([g800], cwd=PLAY)


if __name__ == "__main__":
    main()
