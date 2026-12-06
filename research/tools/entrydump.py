#!/usr/bin/env python3
"""Dump a disassembly window for every IOCS jump-table entry.

Usage: entrydump.py OUTDIR [BYTES]
Writes OUTDIR/<ENTRY>.txt (one per entry) with the resolution chain and
BYTES (hex, default 60) of code at the final target. Calls/jumps that land on
another table entry's final target are annotated with that entry.
"""
import sys, os, re, subprocess, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))  # g850rom
from g850rom import load_banks, load_base, image, resolve, NBANKS
from jumptable import decode, load_names

DIS = os.path.expanduser("~/tools/z88dk/bin/z88dk-dis")
HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    out = sys.argv[1]
    n = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x60
    os.makedirs(out, exist_ok=True)
    banks, base = load_banks(), load_base()
    rows = decode(banks)
    names = load_names(os.path.join(HERE, "..", "csv", "iocs_names.csv"))
    # final-target -> entry label (bank-0 targets are global; others are per bank)
    tmap = {}
    for r in rows:
        if r["kind"] == "DATA":
            continue
        lab = f"IOCS_{r['entry']:04X}" + (f"/{names[r['entry']]['name']}" if r["entry"] in names else "")
        tmap.setdefault((r["fbank"] if r["final"] >= 0xC000 else 0, r["final"]), lab)
    imgs = {}
    for b in range(NBANKS):
        p = os.path.join(out, f".img{b:02x}.bin")
        open(p, "wb").write(image(b, banks, base))
        imgs[b] = p
    for r in rows:
        if r["kind"] == "DATA":
            continue
        fb, fa = r["fbank"], r["final"]
        hops = resolve(r["bank"] if r["kind"] == "FAR" else 0, r["target"], banks)
        lines = [f"ENTRY {r['entry']:04X}  kind={r['kind']}  chain=" + " -> ".join(f"{b:02X}:{a:04X}" for b, a in hops)]
        if r["entry"] in names:
            lines.append(f"KNOWN: {names[r['entry']]['name']} — {names[r['entry']]['description']} [{names[r['entry']]['source']}]")
        dis = subprocess.run([DIS, "-mz80", "-o", "0", "-s", hex(fa), "-e", hex(min(fa + n, 0xFFFF)), imgs[fb]],
                             capture_output=True, text=True).stdout
        for l in dis.splitlines():
            m = re.search(r"(call|jp|jr)\s+(?:[a-z]+,)?\$([0-9a-f]{4})", l)
            ann = ""
            if m:
                t = int(m.group(2), 16)
                key = (fb if t >= 0xC000 else 0, t)
                if key in tmap:
                    ann = f"   ; = {tmap[key]}"
            lines.append(l.rstrip() + ann)
        open(os.path.join(out, f"{r['entry']:04X}.txt"), "w").write("\n".join(lines) + "\n")
    for p in imgs.values():
        os.unlink(p)
    print(f"{sum(1 for r in rows if r['kind']!='DATA')} entries dumped to {out}")


if __name__ == "__main__":
    main()
