#!/usr/bin/env python3
"""Build the documentation site (docsify) into build/site/, for GitHub Pages or a local preview.

The pages stay where they are in the repository (pocketkit/README.md, Sharp-PC-G850VS/docs/,
pkforth/docs/, ...): this copies the ones the sidebar (site/_sidebar.md) names into build/site/
with the same paths, so their relative links work as they do on GitHub. A link to anything that
is not a page of the site (an example's .asm, an include file, AGENTS.md, a folder) is pointed at
the file on GitHub instead.

    python3 site/build.py                          # then: npx docsify-cli serve build/site
    python3 site/build.py --repo URL --branch NAME # where the links to other files go

It fails when a sidebar entry has no page, when a chapter of a guide is not in the sidebar, or
when a link between pages goes to no page or no heading (ids as docsify makes them).
"""
import argparse
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SITE = os.path.join(ROOT, "site")
# the chapters of the guides: each must be in the sidebar
GUIDES = ["pocketkit/docs", "Sharp-PC-G850VS/docs", "pkforth/docs"]

LINK = re.compile(r"(\]\()([^)\s]+)(\))|^(\[[^\]]+\]:\s+)(\S+)", re.M)


def sidebar_pages():
    """The repository paths of the pages the sidebar links to (absolute docsify routes)."""
    pages = []
    for route in re.findall(r"\]\((/[^)]*)\)", open(os.path.join(SITE, "_sidebar.md"), encoding="utf-8").read()):
        if route == "/":
            continue
        p = route.lstrip("/")
        pages.append(p + "README.md" if p.endswith("/") else p + ".md")
    return pages


def rewrite(text, page, pages, repo, branch):
    """Point the links of page (a repository path) that leave the site at GitHub."""
    here = os.path.dirname(page)
    out, fence = [], False
    for line in text.split("\n"):
        if line.lstrip().startswith(("```", "~~~")):
            fence = not fence
        if fence:
            out.append(line)
            continue

        def fix(m):
            pre, url, post = (m.group(1), m.group(2), m.group(3)) if m.group(1) else (m.group(4), m.group(5), "")
            if re.match(r"[a-z][a-z0-9+.-]*:|#|/", url, re.I):
                return m.group(0)
            path, _, frag = url.partition("#")
            target = os.path.normpath(os.path.join(here, path)).replace(os.sep, "/")
            # the repository's README.md is the site's introduction (site/README.md), which does
            # not have its sections: a link to one of them goes to GitHub
            if (target == "README.md" and not frag) or target in pages:
                return m.group(0)
            if target.startswith(".."):
                sys.exit(f"{page}: link {url} leaves the repository")
            full = os.path.join(ROOT, target)
            if not os.path.exists(full):
                sys.exit(f"{page}: link {url}: no {target}")
            kind = "tree" if os.path.isdir(full) else "blob"
            return f"{pre}{repo}/{kind}/{branch}/{target}{'#' + frag if frag else ''}{post}"

        out.append(LINK.sub(fix, line))
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--repo", default=os.environ.get("SITE_REPO", "https://github.com/monflabs/pocketkit"))
    ap.add_argument("--branch", default=os.environ.get("SITE_BRANCH", "main"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "site"))
    args = ap.parse_args()

    pages = sidebar_pages()
    missing = [p for p in pages if not os.path.isfile(os.path.join(ROOT, p))]
    if missing:
        sys.exit("the sidebar names pages that do not exist: " + ", ".join(missing))
    for g in GUIDES:
        for dirpath, _, files in os.walk(os.path.join(ROOT, g)):
            for f in files:
                p = os.path.relpath(os.path.join(dirpath, f), ROOT).replace(os.sep, "/")
                if f.endswith(".md") and p not in pages:
                    sys.exit(f"{p} is not in site/_sidebar.md")

    shutil.rmtree(args.out, ignore_errors=True)
    os.makedirs(args.out)
    for f in ["index.html", "_sidebar.md", "README.md"]:
        shutil.copy(os.path.join(SITE, f), os.path.join(args.out, f))
    open(os.path.join(args.out, ".nojekyll"), "w").close()   # Jekyll would hide _sidebar.md
    pageset = set(pages)
    for p in [*pages, "README.md"]:
        src = os.path.join(SITE if p == "README.md" else ROOT, p)
        text = open(src, encoding="utf-8").read()
        dst = os.path.join(args.out, p)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        open(dst, "w", encoding="utf-8").write(rewrite(text, p, pageset, args.repo.rstrip("/"), args.branch))
    bad = check(args.out)
    if bad:
        sys.exit("broken links in the site:\n" + "\n".join(f"  {p}: {u} ({why})" for p, u, why in bad))
    print(f"{len(pages) + 1} pages in {os.path.relpath(args.out, os.getcwd())}")


def slug(heading):
    """A heading's id, as docsify makes it."""
    s = re.sub(r"`([^`]*)`", r"\1", heading)
    s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", s)
    s = re.sub(r"<[^>]+>", "", s.strip().lower())
    s = re.sub(r"[\u2000-\u206F\u2E00-\u2E7F\\'!\"#$%&()*+,./:;<=>?@\[\]^`{|}~]", "", s)
    return re.sub(r"\s", "-", s)


def lines(path):
    """The lines of a markdown file outside its code blocks."""
    fence = False
    for line in open(path, encoding="utf-8"):
        if line.lstrip().startswith(("```", "~~~")):
            fence = not fence
        elif not fence:
            yield line


def check(out):
    """Every relative link of the site goes to one of its pages, and to an id there: [(page, link, why)]."""
    ids = {}
    pages = [os.path.relpath(os.path.join(d, f), out) for d, _, fs in os.walk(out) for f in fs if f.endswith(".md") and f != "_sidebar.md"]
    for p in pages:
        seen, found = {}, set()
        for line in lines(os.path.join(out, p)):
            found.update(re.findall(r'\bid="([^"]+)"', line))
            m = re.match(r"#{1,6}\s+(.*)", line)
            if m:
                k = slug(m.group(1))
                n = seen.get(k, 0)
                seen[k] = n + 1
                found.add(k if n == 0 else f"{k}-{n}")
        ids[os.path.normpath(p)] = found
    bad = []
    for p in pages:
        for line in lines(os.path.join(out, p)):
            for url in re.findall(r"\]\(([^)\s]+)\)", line):
                if re.match(r"[a-z][a-z0-9+.-]*:|/", url, re.I):
                    continue
                path, _, frag = url.partition("#")
                t = os.path.normpath(os.path.join(os.path.dirname(p), path)) if path else os.path.normpath(p)
                if t not in ids:
                    bad.append((p, url, "no such page"))
                elif frag and frag not in ids[t] and frag.lower() not in ids[t]:
                    bad.append((p, url, "no such heading"))
    return bad


if __name__ == "__main__":
    main()
