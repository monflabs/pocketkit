#!/usr/bin/env python3
"""Decode the bank-0 IOCS jump table (BB2F-BFFF).

Usage: jumptable.py [--names names.csv] [--csv | --md]
Each entry is JP nn (3 bytes), CALL 93CBh/DB bank/DW addr (6 bytes),
or a plain CALL nn (3 bytes, used by a few multi-call stubs).
"""
import sys, csv, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))  # g850rom
from g850rom import load_banks, image, rd16, resolve, TRAMPOLINE

START, END = 0xBB2F, 0xBFFD   # BFFD-BFFF holds 3 data bytes (01 09 93)


def decode(banks):
    mem = image(0, banks)
    a, out = START, []
    while a < END:
        op = mem[a]
        if op == 0xCD and rd16(mem, a + 1) == TRAMPOLINE:
            kind, bank, tgt, size = "FAR", mem[a + 3], rd16(mem, a + 4), 6
        elif op == 0xC3:
            kind, bank, tgt, size = "JP", 0, rd16(mem, a + 1), 3
        elif op == 0xCD:
            kind, bank, tgt, size = "CALL", 0, rd16(mem, a + 1), 3
        else:
            kind, bank, tgt, size = "DATA", 0, op, 1
        fb, fa = resolve(bank, tgt, banks)[-1] if kind != "DATA" else (0, 0)
        out.append(dict(entry=a, kind=kind, bank=bank, target=tgt, fbank=fb, final=fa))
        a += size
    return out


def load_names(path):
    names = {}
    if path and os.path.exists(path):
        for r in csv.DictReader(open(path)):
            names[int(r["entry"], 16)] = r
    return names


def main():
    args = sys.argv[1:]
    npath = args[args.index("--names") + 1] if "--names" in args else \
        os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "csv", "iocs_names.csv")
    names = load_names(npath)
    rows = decode(load_banks())
    if "--md" in args:
        print("| Entry | Kind | → Bank:Final | Name | Conf. | Description |")
        print("|---|---|---|---|---|---|")
        for r in rows:
            if r["kind"] == "DATA":
                continue
            n = names.get(r["entry"], {})
            d = n.get("description", "").replace("|", "\\|")
            c = {"emulator": "✓✓", "verified": "✓", "likely": "~", "guess": "?"}.get(n.get("confidence", ""), "")
            print(f"| {r['entry']:04X} | {r['kind']} | {r['fbank']:02X}:{r['final']:04X} | "
                  f"{n.get('name','')} | {c} | {d} |")
        return
    if "--csv" in args:
        w = csv.writer(sys.stdout)
        w.writerow(["entry", "kind", "bank", "target", "final_bank", "final", "name", "source", "description"])
        for r in rows:
            n = names.get(r["entry"], {})
            w.writerow([f"{r['entry']:04X}", r["kind"], f"{r['bank']:02X}", f"{r['target']:04X}",
                        f"{r['fbank']:02X}", f"{r['final']:04X}", n.get("name", ""), n.get("source", ""),
                        n.get("description", "")])
        return
    for r in rows:
        n = names.get(r["entry"], {})
        t = f"{r['bank']:02X}:{r['target']:04X}" if r["kind"] != "DATA" else f"{r['target']:02X}"
        f = f"{r['fbank']:02X}:{r['final']:04X}" if r["kind"] != "DATA" else ""
        print(f"{r['entry']:04X}  {r['kind']:<4} {t:<8} -> {f:<8}  {n.get('name',''):<10} {n.get('description','')}")


if __name__ == "__main__":
    main()
