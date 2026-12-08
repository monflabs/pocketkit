#!/usr/bin/env python3
"""Turn text into PC-G850V(S) key codes, for typing BASIC or monitor commands on rt850.

Usage: keys.py TEXT        e.g.  keys.py "PRINT 1"  ->  39 05 31 16 06 1E 2C
Append 28 (RETURN) yourself. Use the output after rt850's "keys" command or in an
example's "; @keys" line. Characters come from the KEY2ASC table at 8AC5h (6 bytes per
key code): the CAPS or plain column first, else the SHIFT column (code + 80h).
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
from g850rom import load_banks  # noqa: E402

TABLE = 0x8AC5


def keymap():
    b0 = bytes(load_banks()[0])
    def ent(k):
        o = TABLE - 0x8000 + 6 * k
        return b0[o:o + 6]
    m = {}
    for k in range(1, 0x53):
        e = ent(k)
        for c in (e[4], e[0]):                  # CAPS column, then plain
            if c and c < 0x80 and c not in m:
                m[c] = k
    for k in range(1, 0x53):
        c = ent(k)[2]                           # SHIFT column
        if c and c < 0x80 and c not in m:
            m[c] = k | 0x80
    return m


def keys(text):
    m = keymap()
    return " ".join("%02X" % m[ord(c)] for c in text)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    print(keys(sys.argv[1]))
