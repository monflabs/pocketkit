#!/usr/bin/env python3
"""Download the PC-G850VS ROM image from the PockEmul project into this folder.

    python3 roms/fetch.py                  # asks whether you own a PC-G850V or PC-G850VS
    python3 roms/fetch.py --own-machine    # you do: no question (for scripts)

The files come from a pinned PockEmul commit and are checked against SHA1SUMS; they are
installed only if all of them match. Nothing is done if the image is already here and
correct. The files are Sharp's firmware: they are not part of the repository (README.md),
and are downloaded only for owners of the machine. A dump of your own machine, put here,
is used instead.
"""
import hashlib, os, sys, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
URL = ("https://raw.githubusercontent.com/matsumo/PockEmul/"
       "f151af4e93a3b49fb49500e69f0c60914efa6ae1/resources/G850V/")


def sums():
    out = {}
    for line in open(os.path.join(HERE, "SHA1SUMS")):
        h, name = line.split()
        out[name] = h
    return out


def ok(name, h):
    p = os.path.join(HERE, name)
    return os.path.exists(p) and hashlib.sha1(open(p, "rb").read()).hexdigest() == h


OWN_DUMP = ("To use a dump of your own machine instead, put base.bin and rom00.bin to rom15.bin in\n"
            "  %s\nthen run this again." % HERE)


def confirm_ownership(own):
    """The user's word that they own a PC-G850V(S), before downloading Sharp's firmware."""
    if own:
        return True
    why = ("roms: the ROM image is Sharp's firmware, protected by copyright: it is not in the repository.\n"
           "This can download a copy from the PockEmul project, for owners of a PC-G850V or PC-G850VS only.\n"
           + OWN_DUMP)
    if not sys.stdin.isatty():
        print(why + "\nIf you own one, add --own-machine to confirm it and download the image.", file=sys.stderr)
        return False
    print(why)
    try:
        answer = input("Do you own a PC-G850V or PC-G850VS? [y/N] ").strip().lower()
    except (EOFError, KeyboardInterrupt):
        print()
        answer = ""
    if answer not in ("y", "yes"):
        print("roms: nothing was downloaded.", file=sys.stderr)
        return False
    return True


def main(own=False):
    want = sums()
    if all(ok(n, h) for n, h in want.items()):
        print("roms: the ROM image is here and correct")
        return True
    if not confirm_ownership(own):
        return False
    print("roms: downloading the ROM image from PockEmul")
    data = {}
    for name, h in want.items():
        with urllib.request.urlopen(URL + name, timeout=60) as r:
            data[name] = r.read()
        if hashlib.sha1(data[name]).hexdigest() != h:
            print("roms: %s does not match SHA1SUMS, nothing installed" % name, file=sys.stderr)
            return False
    for name, b in data.items():
        tmp = os.path.join(HERE, name + ".part")
        open(tmp, "wb").write(b)
        os.replace(tmp, os.path.join(HERE, name))
    print("roms: %d files downloaded and checked" % len(data))
    return True


if __name__ == "__main__":
    sys.exit(0 if main("--own-machine" in sys.argv[1:]) else 1)
