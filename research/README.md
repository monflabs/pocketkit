# research/

How the developer kit was made. None of this is needed to use the guide, the include files or the examples.

| Path | What is in it |
|---|---|
| `850VS_DISCOVERY.md` | The reverse-engineering notes: memory map, banks, the IOCS jump table, BASIC internals, and a log of what was found and how. |
| `PC-G850VSEng_V3_0.pdf` | *Sharp PC-G850V(S) Users Guide*, the unofficial English translation V3.0 (from J. Wrabetz's German version), used as a source. Not in the repository: download it from the Internet Archive ([PC-G850VSEng_V3_0.pdf](https://archive.org/download/pc-g850vs-manual-english-v1_1/PC-G850VSEng_V3_0.pdf), 5.5 MB) with `curl -fL -o research/PC-G850VSEng_V3_0.pdf https://archive.org/download/pc-g850vs-manual-english-v1_1/PC-G850VSEng_V3_0.pdf` |
| `csv/` | Name tables: `iocs_names.csv` (all 258 IOCS entries, with inputs, outputs and confidence), and the vector tables of the other banks (`bank02_functions.csv`, `bank0d0e_vectors.csv`, `bank13_vectors.csv`, `other_bank_vectors.csv`). `inc/g850.inc` and appendix B of the guide are generated from `iocs_names.csv`. |
| `tools/` | The scripts below. |
| `work/` | Working files from writing the guide: helper-agent briefs and their CSV results, chapter fragments, disassembly chunks, probe programs, `vecscan.py` (checks that every vector of every bank is documented; run it from the project folder), and builds of examples that no longer exist (`old_example_builds/`). Kept for reference only, on the author's machine: the folder is not in the repository (`.gitignore`). |

## Scripts (`tools/`)

Python 3, standard library only unless noted below. Run them from the project folder.

| Script | Purpose |
|---|---|
| `mkguide.py [--run]` | Regenerate `docs/00-introduction.md` (introduction and linked contents), `docs/B-iocs-reference.md` and `examples/README.md`. `--run` first runs every example with `tools/runex.py` and stops if one fails. |
| `mkinc.py` | Regenerate `inc/g850.inc`: every IOCS name from `csv/iocs_names.csv`, then the hand-maintained `g850_extra.inc`. Edit `g850_extra.inc`, not `g850.inc`. |
| `g850_extra.inc` | Hand-maintained constants: RAM variables, ports, codes, far-call vectors, tokens. |
| `jumptable.py` | Decode the bank-0 IOCS jump table BB2F–BFFC (258 entries), merged with the names from `csv/iocs_names.csv`. `--csv` for CSV output, `--md` for a Markdown table. |
| `dis.py BANK ADDR [NBYTES]` | Disassemble with a given bank at C000, e.g. `dis.py 2 C9DC 40`. All arguments are hex. Needs z88dk-dis. |
| `entrydump.py OUTDIR [NBYTES]` | Write one disassembly file per jump-table entry into OUTDIR, noting calls that land on other entries. Used for naming. Needs z88dk-dis. |
| `keys.py TEXT` | Turn text into key codes for rt850's `keys` command or an example's `; @keys` line, from the ROM's KEY2ASC table (e.g. `keys.py "PRINT 1"`; add `28` for RETURN). Used to write `examples/exi_err56.asm`. |
| `bcd.py` | Module (no command line), imported by `mathtest.py`: `encode()` and `decode()` for the 8-byte packed BCD number format. |
| `mathtest.py [N]` | Check the ROM math entry points on rt850 against Python `Decimal` (N random cases per operation, plus fixed cases). Needs the built emulator `tools/rt850/rt850` and `build/booted.ram`. Set `REL=1e-11` to tighten the tolerance. |
| `extract_manual.py PDF` | Dump the PDF manual as text. Needs pypdf; where the system Python refuses `pip install` (PEP 668), use a venv: `python3 -m venv ~/tools/pypdf-venv && ~/tools/pypdf-venv/bin/pip install pypdf`, then run the script with `~/tools/pypdf-venv/bin/python`. |

The scripts use `tools/g850rom.py` (bank loading and far-call resolution) from the developer tools folder.
