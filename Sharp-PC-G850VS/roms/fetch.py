#!/usr/bin/env python3
"""Download the PC-G850VS ROM image from the PockEmul project into this folder.

    python3 Sharp-PC-G850VS/roms/fetch.py

The files come from a pinned PockEmul commit and are checked against SHA1SUMS; they are
installed only if all of them match. Nothing is done if the image is already here and
correct. The files are Sharp's firmware: they are not part of the repository (README.md).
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


def main():
    want = sums()
    if all(ok(n, h) for n, h in want.items()):
        print("roms: the ROM image is here and correct")
        return True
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
    sys.exit(0 if main() else 1)
