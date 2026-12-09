#!/usr/bin/env python3
"""pkforth's PC-G850VS machine words against the real Forth850: the same programs, with the
same keys, compiled by pkforth (--target g850) and run in Forth850, both on rt850.

    python3 Sharp-PC-G850VS/forth/machinecheck.py [name...] [-v]

Each program ends with SNAP, which copies the six rows of the LCD (144 bytes each, read with
VIEW) to 5000h; the two copies must be identical. Forth850 prints its OK prompt after the
program, so the screens themselves are not compared. The ROM's cursor blink (7965h bit 2) is
turned off for Forth850, as pkforth's GETKEY does (docs/pkforth/06-differences-from-forth850.md).

Covers the words both have: GETKEY KEY INKEY KEY? KEY-CLEAR DRAW VIEW REVERSE ACCEPT EDIT,
with AT-XY X@ Y@ EMIT TYPE PAGE around them.
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402

SNAPBUF, SNAPLEN = 0x5000, 6 * 144     # free in both snapshots: below Forth850's source
                                        # buffer (6000h), above its dictionary (checked)
SNAP = ": SNAP 6 0 DO 0 I AT-XY $5000 I 144 * + 144 VIEW LOOP ;"

# key codes: A 09, B 15, C 13, H 0E, E 04, L 29, O 32, X 12, Y 07, space 1E, RETURN 28, BS 3A,
# LEFT 21, RIGHT 22, UP 20, DOWN 1F, CLS 50
PROGRAMS = [
    ("draw-view", ["CREATE PAT 1 C, 3 C, 7 C, 15 C, 31 C, 63 C, 127 C, 255 C,",
                   ": MAIN PAGE 3 1 AT-XY PAT 8 DRAW 24 0 AT-XY PAT 4 DRAW 'A' EMIT X@ . Y@ .",
                   "  0 1 AT-XY PAD 12 VIEW 0 3 AT-XY PAD 12 DRAW 20 5 AT-XY PAT 8 DRAW SNAP ;"], "", ()),
    ("reverse", [": MAIN PAGE .\" HELLO WORLD\" 0 0 AT-XY 5 REVERSE 6 0 AT-XY 0 REVERSE",
                 "  -3 REVERSE 0 1 AT-XY .\" ABC\" 22 1 AT-XY 4 REVERSE 2 2 AT-XY 1 REVERSE X@ . SNAP ;"], "", ()),
    ("getkey", [": MAIN PAGE 7 0 DO GETKEY . LOOP SNAP ;"], "09 22 21 3A 28 1E 89", ()),
    ("key", [": MAIN PAGE .\" AB\" 1 0 AT-XY KEY . X@ . SNAP ;"], "09", ()),
    ("inkey", [": MAIN PAGE BEGIN KEY? UNTIL INKEY . KEY-CLEAR INKEY . KEY? . .\" DONE\" SNAP ;"], "09",
     ("keybusy 200000",)),
    ("accept", [": MAIN PAGE .\" >\" PAD 20 ACCEPT CR .\" [\" PAD OVER TYPE .\" ] \" . SNAP ;"],
     "0E 04 29 29 32 21 21 3A 28", ()),
    ("accept-insert", [": MAIN PAGE PAD 10 ACCEPT CR PAD SWAP TYPE SNAP ;"],
     "09 15 13 21 21 12 22 07 13 13 13 13 13 13 13 28", ()),
    ("accept-long", [": MAIN PAGE 0 4 AT-XY PAD 60 ACCEPT . SNAP ;"],
     " ".join(["09", "15", "13", "1E"] * 9) + " 20 3A 1F 1F 21 12 28", ()),
    ("accept-cls", [": MAIN PAGE PAD 20 ACCEPT CR PAD SWAP TYPE SNAP ;"], "09 15 13 50 12 07 28", ()),
    ("edit-prompt", [": MAIN PAGE S\" NAME:\" PAD SWAP CMOVE 0 2 AT-XY PAD 30 5 5 5 EDIT CR TYPE SNAP ;"],
     "15 32 15 3A 3A 3A 3A 3A 09 28", ()),
    ("edit-scroll", [": MAIN PAGE 0 5 AT-XY PAD 100 ACCEPT . SNAP ;"],
     " ".join(["0E", "04", "29", "29", "32", "1E"] * 9) + " 20 20 20 20 3A 28", ()),
]


def pkforth_run(name, src, keys, setup):
    fs = os.path.join(rm.OUT, "machinecheck", name + ".fs")
    os.makedirs(os.path.dirname(fs), exist_ok=True)
    open(fs, "w").write("\n".join([SNAP] + src) + "\n")
    asm = fs[:-3] + ".asm"
    r = subprocess.run([rm.machine.PKFORTH, "--target", "g850", fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        return None, "pkforth: " + r.stderr.strip()
    res = rm.RT850().run(asm, dumps=[(SNAPBUF, SNAPLEN)], setup=(["keys " + keys] if keys else []) + list(setup))
    if res.status != "returned":
        return None, "pkforth: the program did not return (%s)" % res.status
    return res.dumps[SNAPBUF], None


def forth850_run(name, src, keys, setup):
    import f850
    r = f850.run([SNAP] + src + ["MAIN"], dump=[(SNAPBUF, SNAPLEN)], name="mc_" + name, keys=keys,
                 setup=["w 7965 11"] + list(setup))
    if r.here >= SNAPBUF:
        return None, "Forth850's dictionary reached %04Xh, the copy of the screen" % r.here
    if r.caught:
        return None, "Forth850: exception %d on line %d" % (r.caught[0][1], r.caught[0][0])
    return r.dumps[SNAPBUF], None


def show(snap):
    """the 6 rows as text art, 144 x 48"""
    return "\n".join("".join("#" if snap[(y // 8) * 144 + x] >> (y % 8) & 1 else "." for x in range(144))
                     for y in range(48))


def main():
    rm.machine.build.ensure_pkforth()
    names = [a for a in sys.argv[1:] if not a.startswith("-")]
    verbose = "-v" in sys.argv
    bad = n = 0
    for name, src, keys, setup in PROGRAMS:
        if names and name not in names:
            continue
        n += 1
        a, err = pkforth_run(name, src, keys, setup)
        b, err2 = (None, None) if err else forth850_run(name, src, keys, setup)
        err = err or err2
        if not err and a != b:
            err = "the screens differ"
        print(("ok    " if not err else "FAIL  ") + name + ("" if not err else ": " + err))
        if (err and a and b) or verbose:
            if a:
                print("  pkforth:\n" + show(a))
            if b and b != a:
                print("  Forth850:\n" + show(b))
        bad += bool(err)
    print("%d/%d programs give the same screen in pkforth and Forth850" % (n - bad, n))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
