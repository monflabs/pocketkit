# Releasing pkforth

A release is a git tag `pkforth-vVERSION` and a GitHub release with one package per system, made by `release.py`. The repository also holds the PC-G850VS kit, so the tag names pkforth.

## 1. Prepare

1. Set the version in `src/version.h` (`PKFORTH_VERSION`).
2. In `CHANGES.md`, describe the release under its version, and replace "(not released yet)" with the date.
3. Check that `pkforth/LICENSE.txt` is present: `release.py` copies it into every binary package and warns when it is missing.
4. Commit and push. The source archive is made from the last commit.

## 2. Build the packages

Run `release.py` on each system, from the repository root. For a binary package it:
1. runs every test of pkforth (`check.py`), and stops if one fails (`--no-check` skips this step);
2. builds a release binary from the same sources, with flags that let it run on other machines of the same system;
3. checks that this binary reports the version and writes the same asm as the tested one, for both targets (and, on a Mac, that it holds both CPUs);
4. writes the package to `pkforth/dist/`: the program, `README.md`, `CHANGES.md`, `LICENSE.txt` and `docs/` (the guide, from `../docs/pkforth/`);
5. adds its SHA-256 to `pkforth/dist/SHA256SUMS`, replacing an older line for the same file.

`--src` makes the source archive instead, with `git archive` from the last commit, without running the tests; it warns when `pkforth/` has uncommitted changes.

| Package | Where | Command |
|---|---|---|
| `pkforth-VERSION-src.tar.gz` | anywhere with git | `python3 pkforth/release.py --src` |
| `pkforth-VERSION-macos-universal.zip` | a Mac (Apple Silicon or Intel); one binary for both, macOS 11 or later | `python3 pkforth/release.py` |
| `pkforth-VERSION-linux-x86_64.tar.gz` | a Linux x86-64 machine with gcc and static C libraries (`libc6-dev` on Debian and Ubuntu) | `python3 pkforth/release.py` |
| `pkforth-VERSION-linux-arm64.tar.gz` | a Linux ARM64 machine, or a Linux ARM64 container on an Apple Silicon Mac (below) | `python3 pkforth/release.py` |
| `pkforth-VERSION-windows-x64.zip` | Windows x64 with Visual Studio's C++ build tools (found automatically) | `py pkforth\release.py` |

The Linux binaries are statically linked, so they run on any Linux distribution of their CPU. The tests need z88dk on each machine (see the root README).

Copy every package and its `SHA256SUMS` line into one `pkforth/dist/` folder. The file lists one line per package; merge the lines of the other machines into it.

### Linux ARM64 on an Apple Silicon Mac

An Apple Silicon Mac runs Linux ARM64 containers natively, so Docker (or Podman) can build and test the ARM package without an ARM machine:

```sh
docker run --rm -it --platform linux/arm64 -v "$PWD":/src -w /src ubuntu:24.04 bash -c '
  apt-get update && apt-get install -y gcc g++ make python3 git &&
  git clone --depth 1 --recurse-submodules --shallow-submodules https://github.com/z88dk/z88dk.git /opt/z88dk && make -C /opt/z88dk/src/z80asm &&
  mkdir -p /opt/z88dk/bin && cp /opt/z88dk/src/z80asm/z88dk-z80asm /opt/z88dk/bin/ &&
  cp /opt/z88dk/src/z80asm/z88dk-z80asm.lib /opt/z88dk/lib/ &&
  Z88DK=/opt/z88dk python3 pkforth/release.py'
```

On an Intel machine the same command works through QEMU emulation, more slowly. A Raspberry Pi or another ARM64 Linux machine needs no container: install gcc, Python 3 and z88dk's assembler as above, then run `release.py`.

## 3. Publish

When every package is in `pkforth/dist/`:

```sh
git tag -a pkforth-vVERSION -m "pkforth VERSION"
git push origin pkforth-vVERSION
gh release create pkforth-vVERSION pkforth/dist/* --title "pkforth VERSION" --notes-file NOTES.md
```

`NOTES.md` is the `CHANGES.md` section of the version. While the repository is private, only people with access to it can see the release.
