#!/usr/bin/env python3
"""Check the examples and links of pkforth's guide (docs/pkforth/*.md).

    python3 pkforth/tests/doc_examples.py        # every chapter
    python3 pkforth/tests/doc_examples.py -v     # also list each example

An example is a ```forth block followed by a line that says what it prints:

    ```forth
    : MAIN  7 2 /MOD . . ;
    ```
    Prints `3 1`.

or, for several lines, by "Prints:" and a ```text block. The program is compiled with
--target z80 and run on z80sim; its output, without trailing spaces and blank lines, must be
exactly that. Those under a heading marked (8086) are compiled with --target 8086 and run on
i86sim. Blocks without such a line are not run.

pkforth's options for an example: a "\\ pkforth OPTIONS" line in it, or, for all the examples
that follow in the page, a line "<!-- pkforth: OPTIONS -->" (an empty one ends them).

Examples of the PC-G850VS pages (08a-1-g850-words.md and 08a-g850.md), and any
in a heading marked (G), are
skipped here: Sharp-PC-G850VS/forth/doc_examples.py compiles them with --target g850 and runs
those that say what they print on rt850, comparing the screen.

Links: every link to #id (Markdown or <a href>) must have an <a id="id"></a> or a heading of that
name in its page; a link to another page (file.md#id) must reach an existing file, and that
anchor in it; a link to any other file or folder must reach one. In the pages of words
(05-words.md and the platform pages), every word's entry must be linked from a
summary table.
"""
import glob, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
DOCS = os.path.join(os.path.dirname(FORTH), "docs", "pkforth")   # the repository's docs/pkforth/
OUT = os.path.join(FORTH, "build", "doc_examples")
sys.path.insert(0, HERE)
import machine  # noqa: E402

BLOCK = re.compile(r"^```forth\n((?:(?!```).)*?)^```\n", re.M | re.S)
PRINTS = re.compile(r"\s*Prints(?: `([^`\n]*)`\.?|:\n+```text\n(.*?)^```)", re.M | re.S)
HEADING = re.compile(r"^#+ .*$", re.M)
OPTIONS = re.compile(r"^<!-- pkforth:(.*?)-->$", re.M)
SRC_OPTIONS = re.compile(r"^\\ pkforth (.*)$", re.M)


def pages():
    """The pages of the documentation: the chapters and their sub-pages (04a-z80.md, 08a-g850.md...)."""
    return sorted(glob.glob(os.path.join(DOCS, "*.md")))


def g850_page(path):
    """the PC-G850VS pages, whose examples need --target g850"""
    return os.path.normpath(path) in (os.path.join(DOCS, "08a-1-g850-words.md"), os.path.join(DOCS, "08a-g850.md"))


def page_name(path, line):
    """a file name for the example at line of path: 05-words-120, 10a-g850-300"""
    return "%s-%d" % (os.path.splitext(os.path.relpath(path, DOCS))[0].replace(os.sep, "-"), line)


def blocks(text, g850=False):
    """(line number, source, expected output or None, target) of each ```forth block: the target
    is g850 on the PC-G850VS pages and in the entry of a machine word (the last heading before it
    is marked (G)), 8086 under a heading marked (8086), else z80."""
    for m in BLOCK.finditer(text):
        p = PRINTS.match(text, m.end())
        want = None if not p else p.group(1) if p.group(1) is not None else p.group(2)
        heads = HEADING.findall(text, 0, m.start())
        opts = OPTIONS.findall(text, 0, m.start())
        src = m.group(1)
        if opts and opts[-1].strip():
            src = "\\ pkforth %s\n" % opts[-1].strip() + src
        head = heads[-1] if heads else ""
        yield (text[:m.start()].count("\n") + 1, src, want,
               "g850" if g850 or head.endswith("(G)") else "8086" if head.endswith("(8086)") else "z80")


def examples(text, g850=False):
    """(line number, source, expected output, target) of each example for pkforth's own machines."""
    for line, src, want, target in blocks(text, g850):
        if want is not None and target != "g850":
            yield line, src, want, target


def clean(s):
    lines = [l.rstrip() for l in s.split("\n")]
    while lines and not lines[-1]:
        lines.pop()
    return "\n".join(lines)


def run(src, name, m, out=OUT, execute=True):
    """compile with m's target and run on m: (screen or output text, error)"""
    fs, asm = os.path.join(out, name + ".fs"), os.path.join(out, name + ".asm")
    open(fs, "w").write(src)
    opts = [o for line in SRC_OPTIONS.findall(src) for o in line.split()]
    r = subprocess.run([machine.PKFORTH, *m.options] + opts + [fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        return None, "does not compile: " + r.stderr.strip()
    if not execute:
        return "", None
    res = m.run(asm, max_states=200000000)
    if res.status != "returned":
        return None, "the program did not return (%s)" % res.status
    return clean("\n".join(res.lines)), None


def heading_id(h):
    """GitHub's anchor for a heading."""
    return re.sub(r"[^\w\- ]", "", h.strip().lower()).replace(" ", "-")


def page_ids(text):
    """the anchors of a page: <a id> and headings"""
    ids = set(re.findall(r'<a id="([^"]+)"></a>', text))
    return ids | {heading_id(h) for h in re.findall(r"^#+ (.*)$", text, re.M)}


def check_links(path, text):
    errs = []
    me = os.path.relpath(path, DOCS)
    ids = page_ids(text)
    links = re.findall(r"\]\(#([^)]+)\)", text) + re.findall(r'<a href="#([^"]+)"', text)
    for l in sorted(set(links) - ids):
        errs.append("%s: link to #%s, which does not exist" % (me, l))
    for target in sorted(set(re.findall(r"\]\(([^)#\s]+)(#[^)\s]*)?\)", text))):
        f, anchor = target
        if re.match(r"[a-z]+:", f):
            continue                                    # https: and other URLs
        full = os.path.normpath(os.path.join(os.path.dirname(path), f))
        if not os.path.exists(full):
            errs.append("%s: link to %s, which does not exist" % (me, f))
        elif anchor and f.endswith(".md") and anchor[1:] not in page_ids(open(full, encoding="utf-8").read()):
            errs.append("%s: link to %s%s, which does not exist" % (me, f, anchor))
    if me == "05-words.md" or re.match(r"08[a-h]-", me):
        anchors = re.findall(r'<a id="([^"]+)"></a>', text)
        for a in sorted(set(a for a in anchors if anchors.count(a) > 1)):
            errs.append("%s: two entries with the id %s" % (me, a))
        for a in sorted(set(anchors) - set(links)):
            errs.append("%s: the entry #%s is not in a summary table" % (me, a))
    return errs


def main(verbose=False):
    machine.build.ensure_pkforth()
    os.makedirs(OUT, exist_ok=True)
    machines = {"z80": machine.Z80Sim(), "8086": machine.I86Sim()}
    n = bad = 0
    for path in pages():
        text = open(path, encoding="utf-8").read()
        for err in check_links(path, text):
            print("FAIL  " + err)
            bad += 1
        for line, src, want, target in examples(text, g850_page(path)):
            n += 1
            name = page_name(path, line)
            got, err = run(src, name, machines[target])
            where = "%s:%d" % (os.path.relpath(path, FORTH), line)
            if err or got != clean(want):
                bad += 1
                print("FAIL  %s: %s" % (where, err or "prints %r, the doc says %r" % (got, clean(want))))
            elif verbose:
                print("ok    %s" % where)
    print(("ok    " if not bad else "FAIL  ") + "%d examples in docs/pkforth/ print what the doc says, links checked%s"
          % (n, "" if not bad else " (%d problems)" % bad))
    return not bad


if __name__ == "__main__":
    sys.exit(0 if main("-v" in sys.argv) else 1)
