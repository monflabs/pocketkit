# Developing and releasing @pocketkit/cli

Notes for the maintainers of `pocket` and for AI agents working in `pocketkit/`. Users' documentation is in [`docs/cli/`](../docs/cli/README.md); `README.md` here is the npm page, for users too. This file is not in the npm packages.

## Layout

`@pocketkit/cli` lives in `pocketkit/`, next to the kit (`Sharp-PC-G850VS/`) and pkforth (`pkforth/`).

- `bin/pocket.mjs`: the command line. `src/commands/`: the commands, the same for every target. `src/core/`: shared code (project, tools, Intel HEX, serial).
- `src/targets/NAME/`: everything that depends on the machine, behind the interface `src/targets/index.mjs` describes (its files, build, test, run, deploy, setup and doctor's checks). A new machine is a new folder there, added to `TARGETS`; `test/targets.test.mjs` checks that it has the whole interface.
- `templates/g850/`: what `pocket new` writes, with the project's own AGENTS.md and skills, written for the `pocket` commands. When a kit skill changes, update them too.
- `resources/`: the guides (`docs/`), include files and examples, copied from the kit by `scripts/sync.mjs` (`npm run sync`, also run by `npm test` and `prepack`). Never edit them here.
- `npm/<platform>/`: the four tools packages, `@pocketkit/darwin-universal`, `linux-x64`, `linux-arm64` and `win32-x64`. Their `bin/` is built, not committed.
- `scripts/build_native.py`: builds the four tools for this system into `npm/<platform>/bin/`. `scripts/platforms.mjs`: gives the tools packages the main package's version. `scripts/release/`: the release builds and checks below.

## Working on it

```sh
cd pocketkit
npm install
npm test                       # copies the resources, then unit, project and conformance tests
python3 scripts/build_native.py        # builds the four tools for this system into npm/<platform>/bin/
node scripts/platforms.mjs     # writes npm/<platform>/package.json at the main package's version
npm link                       # puts this copy's `pocket` on the PATH
```

In the repository, `pocket` finds the tools in `npm/<platform>/bin/` first, then those the repository's own checks build (`pkforth/pkforth`, `tools/rt850/rt850`), z88dk in `$Z88DK` or `~/tools/z88dk`, and g800 in `$G800_EXE` or `~/tools/g800`. A tool built there earlier stays first, so after a change to pkforth run `python3 scripts/build_native.py pkforth` again (or set `POCKET_PKFORTH`). `POCKET_PKFORTH`, `POCKET_Z80ASM`, `POCKET_RT850` and `POCKET_G800` override each one; `POCKET_ROMS` gives the ROM image's folder, and `POCKETKIT_HOME` the cache (`~/.pocketkit`).

The conformance test checks `pocket` against the kit's Python tools:
- the 214 assembly examples must give the same bytes as `runex.py`, and pass;
- the 14 Forth applications must give the same `.bin`, `.hex` and `.txt` as `g850build.py`;
- the kit's and pkforth's Forth tests for the g850 must pass (42 of them; the 3 that compile for `--target z80` are left out).

`test/basic.test.mjs` runs the kit's BASIC examples, and sends a program both ways through the ROM's own TEXT > Sio code, which rt850 emulates at the bit level of the 11-pin port.

Before reporting a change as done, run `npm test` here and `python3 check.py` at the repository's root.

## The native tools

`build_native.py` downloads its sources at fixed versions and checks their SHA-256: z88dk 2.5, g800 `g800src_20250727.tgz` and SDL2 2.32.10. It needs:
- **macOS:** Xcode's command-line tools and cmake.
- **Linux:** gcc, g++, make, perl, cmake, and the X11 and ALSA/PulseAudio development headers that SDL2 uses. `scripts/release/build-linux.sh` installs them in a container.
- **Windows:** Visual Studio's C compiler (2022 or its Build Tools) for pkforth and rt850, and MSYS2's MinGW gcc for g800.

z80asm reports its version as `26997-37960a1a59-20261111` on every system: that is how z88dk 2.5 names itself.

Linux binaries need a C library at least as recent as the build system's, so they are built on Ubuntu 22.04: they need glibc 2.35 at most (Ubuntu 22.04, Debian 12 and later). pkforth and rt850 are static.

## Releasing

Five packages, all public on npm, in the `@pocketkit` organisation: the four tools packages, then `@pocketkit/cli`, which lists them as `optionalDependencies` (npm installs only the one for the user's system). 0.8.0 was the first release, on 2026-12-10, tagged `v0.8.0`.

A published version can never be published again (npm allows unpublishing for 72 hours only, and not the reuse of the number): a fix is a new version.

**1. Version.** Set `version` in `package.json`, run `node scripts/platforms.mjs` (it gives the four tools packages the same version, and the CLI's `optionalDependencies`), commit and push. Build from that commit, each system from a copy of the committed tree, `git archive HEAD` (a macOS `tar` adds `._` files that break the tests on Linux and Windows).

**2. Build each tools package**, each with its tests run against the tools just built:

| Package | Where | How |
|---|---|---|
| `darwin-universal` | a Mac | `python3 scripts/build_native.py`, `npm test`, then `npm pack` in `npm/darwin-universal/` |
| `linux-x64` | any x86-64 machine with Docker (our Linux VM) | `pocketkit/scripts/release/build-linux.sh x64` |
| `linux-arm64` | a Mac with Apple Silicon and Docker Desktop (native, no emulation), or any ARM64 Linux with Docker | `pocketkit/scripts/release/build-linux.sh arm64` |
| `win32-x64` | Windows with VS 2022 Build Tools, MSYS2 MinGW, Python and Node (our Windows VM) | `pocketkit\scripts\release\build-windows.cmd` |

`build-linux.sh` builds in an `ubuntu:22.04` container, with Node from nodejs.org checked against its SHA-256, and prints the newest glibc each tool needs. The Linux and macOS builds are reproducible (the same bytes from the same commit); Windows executables carry build timestamps.

The GitHub workflow `.github/workflows/pocketkit.yml` builds and tests the four packages too, and keeps them as artifacts. It is disabled: it runs only when started by hand (`gh workflow run pocketkit`, or the Actions tab).

**3. Gather the tarballs** in `pocketkit/build/release/` (git-ignored): the four `pocketkit-<platform>-<version>.tgz`, and the CLI's, `npm pack --pack-destination build/release` in `pocketkit/` (its `prepack` copies the resources first).

**4. Check them as a user would**, before publishing. On Linux, in a clean Debian 12 container, `scripts/release/check-install.sh x64|arm64 ROMS build/release` installs the CLI and the tools package and builds and tests a Forth, an assembly and a BASIC project. ROMS is a folder with the ROM image, given as `POCKET_ROMS`. On macOS and Windows, do the same by hand in an empty folder: `npm install` the two tarballs, then `pocket doctor`, `pocket new`, `build`, `test`.

**5. Publish**, the tools packages first, the CLI last, so its optional dependencies exist when someone installs it. Do it in a real terminal, not through an agent's shell: npm asks for two-factor approval in the browser for each package and waits for it, which needs a terminal (`npm login` first; the account must be in the `pocketkit` organisation):

```sh
cd pocketkit/build/release
V=0.8.0   # the version
for f in darwin-universal linux-x64 linux-arm64 win32-x64 cli; do npm publish pocketkit-$f-$V.tgz || break; done
```

**6. Check the registry.** New packages take a few minutes to be visible (about 3 for 0.8.0). Each package's `dist.shasum` must be the local tarball's:

```sh
for p in cli darwin-universal linux-x64 linux-arm64 win32-x64; do npm view @pocketkit/$p@$V dist.shasum; shasum pocketkit-$p-$V.tgz; done
```

Then install from npm: `scripts/release/check-install.sh x64|arm64 ROMS npm` on Linux, and `npx @pocketkit/cli@$V doctor`, `new`, `build`, `test` in an empty folder on macOS and Windows.

**Wait until every tarball downloads before installing.** A package's metadata can be visible (`npm view` works) before its tarball is: for 0.9.0, `linux-x64` and `win32-x64` answered 404 for about 5 minutes after the others worked, and npm's CDN keeps such a 404 for a few minutes once it is asked. npm skips an optional dependency it cannot download without an error, so `pocket` then installs without its tools (doctor: `pkforth: not found`). And npx keeps that incomplete install in its cache (`~/.npm/_npx`, or `%LocalAppData%\npm-cache\_npx`): clear it before trying again. Check the tarballs first:

```sh
for p in cli darwin-universal linux-x64 linux-arm64 win32-x64; do curl -s -o /dev/null -w "$p %{http_code}\n" https://registry.npmjs.org/@pocketkit/$p/-/$p-$V.tgz; done
```

**7. Tag** the commit the packages were built from, and push the tag: `git tag -a v$V -m "..."`, `git push origin v$V`.
