#!/usr/bin/env python3
"""Make pkforth's release files (see RELEASING.md).

    python3 pkforth/release.py          # this machine's package, after running every test
    python3 pkforth/release.py --src    # the source archive (from the last commit)
    python3 pkforth/release.py --no-check

The package goes in pkforth/dist/, with its SHA-256 in dist/SHA256SUMS:
    pkforth-VERSION-macos-universal.zip     one binary for Apple Silicon and Intel, macOS 11+
    pkforth-VERSION-linux-x86_64.tar.gz     statically linked: runs on any Linux of that CPU
    pkforth-VERSION-linux-arm64.tar.gz
    pkforth-VERSION-windows-x64.zip         MSVC with the C runtime linked in (/MT)
    pkforth-VERSION-src.tar.gz              pkforth/ as committed: builds with any C compiler
Each binary package holds the program, README.md, CHANGES.md, LICENSE.txt (if there is
one) and the guide (../docs/pkforth/, as docs/). The version comes from src/version.h.
"""
import hashlib, os, platform, re, shutil, subprocess, sys, tarfile, time, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
DIST = os.path.join(HERE, "dist")
STAGE = os.path.join(HERE, "build", "release")
sys.path.insert(0, HERE)
import build  # noqa: E402


def version():
    return re.search(r'#define PKFORTH_VERSION "([^"]+)"', open(os.path.join(HERE, "src", "version.h")).read()).group(1)


def system_tag():
    s = platform.system()
    m = platform.machine().lower()
    arch = {"amd64": "x64" if s == "Windows" else "x86_64", "x86_64": "x86_64", "aarch64": "arm64",
            "arm64": "arm64"}.get(m, m)
    if s == "Darwin":
        return "macos-universal"
    return "%s-%s" % (s.lower(), arch)


def release_flags(tag):
    """Extra compiler flags and environment for a binary that runs on other machines."""
    cc, msvc, _ = build.compiler()
    if tag.startswith("macos"):
        return ["-arch", "arm64", "-arch", "x86_64"], {"MACOSX_DEPLOYMENT_TARGET": "11.0"}
    if msvc:
        return ["/MT"], None
    return ["-static", "-s"], None      # Linux, or MinGW on Windows: no shared C library, no symbols


def sha256(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


def record(archive):
    """Add or replace the archive's line in dist/SHA256SUMS."""
    sums = os.path.join(DIST, "SHA256SUMS")
    name = os.path.basename(archive)
    lines = [l for l in open(sums).read().splitlines() if not l.endswith("  " + name)] if os.path.exists(sums) else []
    lines.append("%s  %s" % (sha256(archive), name))
    open(sums, "w", newline="\n").write("\n".join(sorted(lines, key=lambda l: l.split()[1])) + "\n")


def binary_package(ver, check):
    tag = system_tag()
    if check:
        r = subprocess.run([sys.executable, os.path.join(HERE, "check.py")])
        if r.returncode:
            sys.exit("the tests failed: no package made")
    name = "pkforth-%s-%s" % (ver, tag)
    stage = os.path.join(STAGE, name)
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)

    # the release binary: the same sources as the tested one, with portability flags
    build.ensure_pkforth()              # also generates src/embedded.c
    srcs = [s for s in build.files("src/*.c") + build.files("src/*/*.c") if not s.endswith("embedded.c")]
    flags, env = release_flags(tag)
    prog = build.compile(os.path.join(stage, "pkforth"), srcs + [build.EMBEDDED],
                         includes=[os.path.join(HERE, "src")], extra=flags, env_extra=env)

    # smoke test: it reports the version and writes the same asm as the tested build
    out = subprocess.run([prog, "--version"], capture_output=True, text=True).stdout.strip()
    if out != "pkforth " + ver:
        sys.exit("the release binary says %r, expected 'pkforth %s'" % (out, ver))
    for t in ("z80", "g850"):
        a, b = (os.path.join(STAGE, "smoke-%s-%s.asm" % (t, k)) for k in ("test", "rel"))
        for exe, asm in ((build.PKFORTH, a), (prog, b)):
            subprocess.run([exe, "--target", t, os.path.join(HERE, "tests", "control.fs"), "-o", asm], check=True)
        if open(a, "rb").read() != open(b, "rb").read():
            sys.exit("the release binary writes different asm than the tested one (--target %s)" % t)
    if tag == "macos-universal":
        archs = subprocess.run(["lipo", "-archs", prog], capture_output=True, text=True).stdout.split()
        if sorted(archs) != ["arm64", "x86_64"]:
            sys.exit("not a universal binary: " + " ".join(archs))

    for f in ("README.md", "CHANGES.md", "LICENSE.txt"):
        if os.path.exists(os.path.join(HERE, f)):
            shutil.copy(os.path.join(HERE, f), stage)
        elif f == "LICENSE.txt":
            print("release: WARNING: pkforth/LICENSE.txt is missing: the package has no licence", file=sys.stderr)
    shutil.copytree(os.path.join(os.path.dirname(HERE), "docs", "pkforth"), os.path.join(stage, "docs"))   # the guide
    for f in os.listdir(os.path.join(stage, "docs")):           # its links to the site's other parts go to GitHub
        p = os.path.join(stage, "docs", f)
        text = open(p, encoding="utf-8", newline="").read()
        with open(p, "w", encoding="utf-8", newline="") as o:
            o.write(text.replace("](../", "](https://github.com/monflabs/pocketkit/blob/main/docs/"))

    os.makedirs(DIST, exist_ok=True)
    if tag.startswith("linux"):
        archive = os.path.join(DIST, name + ".tar.gz")
        with tarfile.open(archive, "w:gz") as t:
            t.add(stage, arcname=name, filter=lambda i: setattr(i, "mode", 0o755 if i.isdir() or
                                                                  i.name.endswith("/pkforth") else 0o644) or i)
    else:
        archive = os.path.join(DIST, name + ".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for root, _, files in os.walk(stage):
                for f in sorted(files):
                    p = os.path.join(root, f)
                    info = zipfile.ZipInfo(os.path.join(name, os.path.relpath(p, stage)).replace(os.sep, "/"),
                                           date_time=time.localtime(os.path.getmtime(p))[:6])
                    info.external_attr = (0o755 if f == "pkforth" else 0o644) << 16
                    info.compress_type = zipfile.ZIP_DEFLATED
                    z.writestr(info, open(p, "rb").read())
    record(archive)
    return archive


def source_package(ver):
    dirty = subprocess.run(["git", "status", "--porcelain", "--", HERE], capture_output=True, text=True, cwd=HERE).stdout
    if dirty.strip():
        print("release: WARNING: pkforth/ has uncommitted changes; the source archive is the last commit",
              file=sys.stderr)
    os.makedirs(DIST, exist_ok=True)
    archive = os.path.join(DIST, "pkforth-%s-src.tar.gz" % ver)
    subprocess.run(["git", "archive", "--format=tar.gz", "--prefix=pkforth-%s/" % ver, "-o", archive, "HEAD:pkforth"],
                   check=True, cwd=os.path.dirname(HERE))     # from the root: in pkforth/ git archive keeps only that folder
    record(archive)
    return archive


if __name__ == "__main__":
    v = version()
    path = source_package(v) if "--src" in sys.argv else binary_package(v, "--no-check" not in sys.argv)
    print("release: %s (%d bytes)" % (os.path.relpath(path), os.path.getsize(path)))
