# tools/

| Tool | Purpose |
|---|---|
| `g850build.py SOURCE [--org ADDR]` | Assemble a program and write `../build/NAME.bin`, `NAME.hex` (Intel HEX) and `NAME.txt` (bytes to type in with the monitor, with checksums) for moving it to a machine or to PockEmul. See [Getting started](../docs/01-getting-started.md). |
| `sendhex.py PORT FILE [--baud N] [--noflow]` | Send a file (normally `NAME.hex`) to a PC-G850V(S) through a serial adapter, 8N1 with RTS/CTS, while the monitor waits in `R`. Standard library only (macOS, Linux). Not yet tried on hardware. |
| `runex.py [PREFIX] [-v]` | Assemble `../examples/*.asm` (or the ones whose name starts with PREFIX), run each on rt850 from 0100h and check its `; @expect` lines: screen text read back from LCD memory, memory, registers, pixels, ports. `-v` shows the final screen. The directives are listed in its docstring. Use it for your own programs too: put them in `examples/`. |
| `rt850/` | Command-line emulator that runs the real ROM image in `../roms/`, built on g800's Z80 core. See `rt850/README.md`, which also says where to download g800; g800 itself, with a window, is set up in [Getting started](../docs/01-getting-started.md#15-hello-world-on-g800). `rt850/mkboot.sh` makes the snapshots `../build/booted.ram` and `../build/user.ram` that runex.py starts from. |
| `g850rom.py` | Helpers that load the ROM banks. runex.py uses them to read the ROM font, and the research scripts use them too. |

runex.py needs z88dk in `~/tools/z88dk`. Its output goes to `../build/examples/`.

The scripts that analyse the ROM and generate the guide are in `../research/tools/`.
