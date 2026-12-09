#!/usr/bin/env python3
"""The examples of pkforth's documentation that use PC-G850VS machine words (the entries
of docs/pkforth/platforms/g850-words.md and platforms/g850.md, and any marked (G) elsewhere), on rt850 with --target g850. Each is
compiled; those followed by "Prints ..." are also run, and the screen, without trailing spaces
and blank rows, must be exactly that. pkforth/tests/doc_examples.py runs the other examples on
z80sim.

    python3 Sharp-PC-G850VS/forth/doc_examples.py [-v]
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402


def main(verbose=False):
    doc = rm.pkforth_module("doc_examples")
    rm.machine.build.ensure_pkforth()
    out = os.path.join(rm.OUT, "doc_examples")
    os.makedirs(out, exist_ok=True)
    m = rm.RT850()
    n = ran = bad = 0
    for path in doc.pages():
        text = open(path, encoding="utf-8").read()
        for line, src, want, g850 in doc.blocks(text, doc.g850_page(path)):
            if not g850:
                continue
            n += 1
            ran += want is not None
            name = doc.page_name(path, line)
            got, err = doc.run(src, name, m, out=out, execute=want is not None)
            where = "%s:%d" % (os.path.relpath(path, doc.FORTH), line)
            if err or (want is not None and got != doc.clean(want)):
                bad += 1
                print("FAIL  %s: %s" % (where, err or "prints %r, the doc says %r" % (got, doc.clean(want))))
            elif verbose:
                print("ok    %s%s" % (where, "" if want is not None else " (compiled)"))
    print(("ok    " if not bad else "FAIL  ") + "%d machine-word examples in docs/pkforth/ compile on --target g850, "
          "%d run on rt850 print what the doc says%s" % (n, ran, "" if not bad else " (%d problems)" % bad))
    return not bad


if __name__ == "__main__":
    sys.exit(0 if main("-v" in sys.argv) else 1)
