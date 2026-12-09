# research/

How the developer kit was made. None of this is needed to use the guide, the include files or the examples.

| Path | What is in it |
|---|---|
| `850VS_DISCOVERY.md` | The reverse-engineering notes: memory map, banks, the IOCS jump table, BASIC internals, and a log of what was found and how. It is a log: later sections correct earlier ones, and the guide (`../docs/g850/`) and `inc/g850.inc` are the current reference. |
| `PC-G850VSEng_V3_0.pdf` | *Sharp PC-G850V(S) Users Guide*, the unofficial English translation V3.0 (from J. Wrabetz's German version), used as a source. Not in the repository: download it from the Internet Archive ([PC-G850VSEng_V3_0.pdf](https://archive.org/download/pc-g850vs-manual-english-v1_1/PC-G850VSEng_V3_0.pdf), 5.5 MB) with `curl -fL -o research/PC-G850VSEng_V3_0.pdf https://archive.org/download/pc-g850vs-manual-english-v1_1/PC-G850VSEng_V3_0.pdf` |
| `csv/` | Name tables: `iocs_names.csv` (all 258 IOCS entries, with inputs, outputs and confidence), and the vector tables of the other banks (`bank02_functions.csv`, `bank0d0e_vectors.csv`, `bank13_vectors.csv`, `other_bank_vectors.csv`). `inc/g850.inc` and appendix B of the guide are generated from `iocs_names.csv`. |
| `tools/` | The scripts below. |
| `work/` | Working files from writing the guide: helper-agent briefs and their CSV results, chapter fragments, disassembly chunks, probe programs, `vecscan.py` (checks that every vector of every bank is documented; run it from the project folder), and builds of examples that no longer exist (`old_example_builds/`). Kept for reference only, on the author's machine: the folder is not in the repository (`.gitignore`). |

## Scripts (`tools/`)

Python 3, standard library only unless noted below. Run them from the kit folder (`Sharp-PC-G850VS/`), e.g. `python3 research/tools/jumptable.py --md`. The ROM image must be in `roms/` (`python3 roms/fetch.py` downloads it).

| Script | Purpose |
|---|---|
| `mkguide.py [--run]` | Regenerate `../docs/g850/00-introduction.md` (introduction and linked contents), `../docs/g850/B-iocs-reference.md` (from `csv/iocs_names.csv`) and `examples/asm/README.md` (each example described by the first sentence of its comment). `--run` first runs every example with `tools/runex.py` and stops if one fails. |
| `mkinc.py` | Regenerate `inc/g850.inc`: an EQU for every named IOCS entry in `csv/iocs_names.csv` (254: the 4 `UNUSED` slots get none), then the hand-maintained `g850_extra.inc`. Edit those two, not `g850.inc`. |
| `g850_extra.inc` | Hand-maintained constants: RAM variables, ports, codes, far-call vectors, tokens. |
| `jumptable.py [--names FILE] [--csv \| --md]` | Decode the bank-0 IOCS jump table BB2F–BFFC (258 entries: 102 `JP`, 152 far calls, 4 plain `CALL`), following each to its final bank and address, merged with the names from `csv/iocs_names.csv` (or FILE). `--csv` for CSV output, `--md` for the Markdown table of `850VS_DISCOVERY.md` Appendix A. |
| `dis.py BANK ADDR [NBYTES]` | Disassemble with a given bank at C000, e.g. `dis.py 2 C9DC 40`. All arguments are hex; NBYTES defaults to 40. Needs z88dk-dis (on the PATH, e.g. `~/tools/z88dk/bin`). |
| `entrydump.py OUTDIR [NBYTES]` | Write one disassembly file per jump-table entry into OUTDIR (`BB2F.txt` …, 258 files), noting calls that land on other entries. NBYTES is hex, default 60. Used for naming. Needs z88dk-dis. |
| `keys.py TEXT` | Turn text into key codes for rt850's `keys` command or an example's `; @keys` line, from the ROM's KEY2ASC table (e.g. `keys.py "PRINT 1"`; add `28` for RETURN). Used to write `examples/asm/exi_err56.asm`. |
| `bcd.py` | Module (no command line), imported by `mathtest.py`: `encode()` and `decode()` for the 8-byte packed BCD number format. |
| `mathtest.py [N]` | Check the ROM math entry points on rt850 against Python `Decimal`: FADD, FSUB, FMUL, FDIV, FSQR and FSQRT with N random cases each (default 200) plus 5 fixed ones, then 52 fixed regression cases of other math entries. Exits 1 on a failure. Needs the built emulator `tools/rt850/rt850` and `build/booted.ram` (`python3 check.py --quick` makes both). The tolerance is 1e-9; set `REL=1e-11` to tighten it. |
| `extract_manual.py PDF` | Dump the PDF manual as text. Needs pypdf; where the system Python refuses `pip install` (PEP 668), use a venv: `python3 -m venv ~/tools/pypdf-venv && ~/tools/pypdf-venv/bin/pip install pypdf`, then run the script with `~/tools/pypdf-venv/bin/python -P`. The `-P` is needed: without it, `research/tools/dis.py` hides Python's own `dis` module and pypdf fails to import. Example: `~/tools/pypdf-venv/bin/python -P research/tools/extract_manual.py research/PC-G850VSEng_V3_0.pdf > manual.txt`. |

The scripts use `tools/g850rom.py` (bank loading and far-call resolution) from the developer tools folder.
