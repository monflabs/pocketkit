#!/usr/bin/env python3
"""Check the documentation site (docs/, served as it is by docsify on GitHub Pages).

    python3 docs/check.py                # then, to preview: npx docsify-cli serve docs

It fails when:
- a sidebar entry (docs/_sidebar.md) has no page, or a page is not in the sidebar;
- a relative link goes outside docs/ (GitHub Pages serves docs/ only: link to the file on
  GitHub instead, https://github.com/monflabs/pocketkit/blob/main/...);
- a link between pages goes to no page, or to no heading or <a id> in it (ids as docsify makes them).
"""
import os
import re
import sys

DOCS = os.path.dirname(os.path.abspath(__file__))
NOT_PAGES = {"_sidebar.md"}


def slug(heading):
    """A heading's id, as docsify makes it."""
    s = re.sub(r"`([^`]*)`", r"\1", heading)
    s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", s)
    s = re.sub(r"<[^>]+>", "", s.strip().lower())
    s = re.sub(r"[ -⁯⸀-⹿\\'!\"#$%&()*+,./:;<=>?@\[\]^`{|}~]", "", s)
    return re.sub(r"\s", "-", s)


def lines(path):
    """The lines of a markdown file outside its code blocks."""
    fence = False
    for line in open(path, encoding="utf-8"):
        if line.lstrip().startswith(("```", "~~~")):
            fence = not fence
        elif not fence:
            yield line


def pages():
    out = []
    for d, _, files in os.walk(DOCS):
        for f in files:
            if f.endswith(".md") and f not in NOT_PAGES:
                out.append(os.path.relpath(os.path.join(d, f), DOCS).replace(os.sep, "/"))
    return sorted(out)


def sidebar():
    """The pages the sidebar links to (from its docsify routes)."""
    out = []
    for route in re.findall(r"\]\((/[^)]*)\)", open(os.path.join(DOCS, "_sidebar.md"), encoding="utf-8").read()):
        p = route.lstrip("/")
        out.append(p + "README.md" if p == "" or p.endswith("/") else p + ".md")
    return out


def main():
    bad = []
    all_pages = pages()
    listed = sidebar()
    bad += [f"_sidebar.md: {p} does not exist" for p in listed if p not in all_pages]
    bad += [f"{p} is not in _sidebar.md" for p in all_pages if p not in listed]

    ids = {}
    for p in all_pages:
        seen, found = {}, set()
        for line in lines(os.path.join(DOCS, p)):
            found.update(re.findall(r'\bid="([^"]+)"', line))
            m = re.match(r"#{1,6}\s+(.*)", line)
            if m:
                k = slug(m.group(1))
                n = seen.get(k, 0)
                seen[k] = n + 1
                found.add(k if n == 0 else f"{k}-{n}")
        ids[p] = found
    nlinks = 0
    for p in all_pages:
        for line in lines(os.path.join(DOCS, p)):
            for url in re.findall(r"\]\(([^)\s]+)\)", line):
                if re.match(r"[a-z][a-z0-9+.-]*:|/", url, re.I):
                    continue
                nlinks += 1
                path, _, frag = url.partition("#")
                t = os.path.normpath(os.path.join(os.path.dirname(p), path)).replace(os.sep, "/") if path else p
                if t.startswith(".."):
                    bad.append(f"{p}: {url} leaves docs/ (link to the file on GitHub)")
                elif t.endswith(".md") and t not in ids:
                    bad.append(f"{p}: {url}: no such page")
                elif not t.endswith(".md") and not os.path.exists(os.path.join(DOCS, t)):
                    bad.append(f"{p}: {url}: no such file")
                elif frag and t in ids and frag not in ids[t] and frag.lower() not in ids[t]:
                    bad.append(f"{p}: {url}: no such heading")
    if bad:
        sys.exit("docs/check.py:\n" + "\n".join("  " + b for b in bad))
    print(f"ok    docs/: {len(all_pages)} pages, {nlinks} links between them, all in the sidebar")


if __name__ == "__main__":
    main()
