#!/usr/bin/env python3
"""Check the examples and links of the documentation (pkforth/docs/*.md).

    python3 pkforth/tests/doc_examples.py        # every chapter
    python3 pkforth/tests/doc_examples.py -v     # also list each example

An example is a ```forth block followed by a line that says what it prints:

    ```forth
    : MAIN  7 2 /MOD . . ;
    ```
    Prints `3 1`.

or, for several lines, by "Prints:" and a ```text block. The program is compiled with
--target z80 and run on z80sim; its output, without trailing spaces and blank lines, must be
exactly that. Blocks without such a line are not run.

Links: in each chapter, every link to #id (Markdown or <a href>) must have an <a id="id"></a> or a heading of that
name, and in 05-words.md every word's entry must be linked from the summary tables.
"""
import glob, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
DOCS = os.path.join(FORTH, "docs")
OUT = os.path.join(FORTH, "build", "doc_examples")
sys.path.insert(0, HERE)
import machine  # noqa: E402

BLOCK = re.compile(r"^```forth\n((?:(?!```).)*?)^```\n\s*Prints(?: `([^`\n]*)`\.?|:\n+```text\n(.*?)^```)", re.M | re.S)


def examples(text):
    """(line number, source, expected output) of each example."""
    for m in BLOCK.finditer(text):
        want = m.group(2) if m.group(2) is not None else m.group(3)
        yield text[:m.start()].count("\n") + 1, m.group(1), want


def clean(s):
    lines = [l.rstrip() for l in s.split("\n")]
    while lines and not lines[-1]:
        lines.pop()
    return "\n".join(lines)


def run(src, name, m):
    fs, asm = os.path.join(OUT, name + ".fs"), os.path.join(OUT, name + ".asm")
    open(fs, "w").write(src)
    r = subprocess.run([machine.PKFORTH, "--target", "z80", fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        return None, "does not compile: " + r.stderr.strip()
    res = m.run(asm, max_states=200000000)
    if res.status != "returned":
        return None, "the program did not return (%s)" % res.status
    return clean("\n".join(res.lines)), None


def heading_id(h):
    """GitHub's anchor for a heading."""
    return re.sub(r"[^\w\- ]", "", h.strip().lower()).replace(" ", "-")


def check_links(path, text):
    errs = []
    ids = set(re.findall(r'<a id="([^"]+)"></a>', text))
    ids |= {heading_id(h) for h in re.findall(r"^#+ (.*)$", text, re.M)}
    links = re.findall(r"\]\(#([^)]+)\)", text) + re.findall(r'<a href="#([^"]+)"', text)
    for l in sorted(set(links) - ids):
        errs.append("%s: link to #%s, which does not exist" % (os.path.basename(path), l))
    if os.path.basename(path) == "05-words.md":
        anchors = re.findall(r'<a id="([^"]+)"></a>', text)
        for a in sorted(set(a for a in anchors if anchors.count(a) > 1)):
            errs.append("05-words.md: two entries with the id %s" % a)
        for a in sorted(set(anchors) - set(links)):
            errs.append("05-words.md: the entry #%s is not in a summary table" % a)
    return errs


def main(verbose=False):
    machine.build.ensure_pkforth()
    os.makedirs(OUT, exist_ok=True)
    m = machine.Z80Sim()
    n = bad = 0
    for path in sorted(glob.glob(os.path.join(DOCS, "*.md"))):
        text = open(path, encoding="utf-8").read()
        for err in check_links(path, text):
            print("FAIL  " + err)
            bad += 1
        for line, src, want in examples(text):
            n += 1
            name = "%s-%d" % (os.path.basename(path)[:2], line)
            got, err = run(src, name, m)
            where = "%s:%d" % (os.path.relpath(path, FORTH), line)
            if err or got != clean(want):
                bad += 1
                print("FAIL  %s: %s" % (where, err or "prints %r, the doc says %r" % (got, clean(want))))
            elif verbose:
                print("ok    %s" % where)
    print(("ok    " if not bad else "FAIL  ") + "%d examples in docs/ print what the doc says, links checked%s"
          % (n, "" if not bad else " (%d problems)" % bad))
    return not bad


if __name__ == "__main__":
    sys.exit(0 if main("-v" in sys.argv) else 1)
