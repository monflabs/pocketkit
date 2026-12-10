# roms/

The emulator `tools/rt850` runs the real PC-G850VS firmware, and `tools/runex.py` and the research scripts read it. The image is **not included** in this repository: it is Sharp's copyrighted firmware. The files used here come from the PockEmul emulator project (<https://github.com/matsumo/PockEmul>, folder `resources/G850V`). They can also be dumped from your own machine. (The `pocket` command does not use this folder: `pocket setup` downloads the same image, checked against the same sums and after the same question, into `~/.pocketkit/g850/roms`.)

## Files

The layout is the one used by maruhiro's g800 emulator, which reads these files as they are (set its `rom_dir` to this folder; it also accepts Intel HEX files with the same names and a `.txt` extension):

| File | Size | Contents |
|---|---|---|
| `base.bin` | 64 bytes | RAM 0000h–003Fh as set up by the ROM (restart and interrupt vectors) |
| `rom00.bin` … `rom15.bin` | 16 384 bytes each | ROM banks 00h–15h (22 banks; the names are hex, so `rom0a.bin` … `rom0f.bin` come before `rom10.bin`). Bank 0 is the one at 8000h–BFFFh; any bank can be mapped at C000h–FFFFh through port 69h |

The `.png` files (`g850v.png`, `g850vLeft.png`, `g850vlcd.png`, `g850vsymb.png`) are PockEmul's pictures of the machine, the LCD and its symbols. Nothing in this project uses them.

## Getting the image

**From PockEmul, automatically.** `python3 roms/fetch.py` (from the kit's folder, on any system) first asks whether you own a PC-G850V or PC-G850VS, and downloads only if you do. It then downloads the 23 files from the pinned commit below, checks them against [`SHA1SUMS`](SHA1SUMS) and installs them here only if all of them match. It does nothing if the image is already here and correct. `check.py` (and `make check`) runs it. Without a terminal (a script), `--own-machine` gives the answer: `python3 roms/fetch.py --own-machine`, or `python3 check.py --own-machine`.

**From PockEmul, by hand.** Run this in the `roms/` folder. The URL is pinned to the PockEmul commit the files were checked against (the folder is named `G850V` there, and it holds the image the guide was tested with):

```sh
curl -fL --remote-name-all "https://raw.githubusercontent.com/matsumo/PockEmul/f151af4e93a3b49fb49500e69f0c60914efa6ae1/resources/G850V/{base,rom00,rom01,rom02,rom03,rom04,rom05,rom06,rom07,rom08,rom09,rom0a,rom0b,rom0c,rom0d,rom0e,rom0f,rom10,rom11,rom12,rom13,rom14,rom15}.bin"
```

It downloads the 23 `.bin` files. Then check them against the list below. The pictures are in the same PockEmul folder if you want them. The firmware remains Sharp's: use it with a machine you own.

**From your own machine.** Use a small machine-code program that maps each bank at C000h (port 69h, see [chapter 2](../../docs/g850/02-basics.md) of the guide) and sends its 16 KB to a PC through the serial port. One method, with the number of banks of each model, is described by ht_deko: "PC-G850 の ROM を吸い出す", <https://qiita.com/ht_deko/items/87cadc38c9693b8d9615>. `base.bin` is the 64 bytes at 0000h after a reset.

## Checking a dump

The guide and the examples were tested with the image below (`shasum -a 1 base.bin rom*.bin` in this folder). It is byte for byte the PockEmul image of the command above. A dump of another PC-G850VS should give the same bytes. A PC-G850V or a different ROM revision may differ, and then the addresses in the guide may not hold.

```
ee6cddc306a5d647b4659cbeae4f7c52d464c9fe  base.bin
8b85d07e6f2fa048f8a958c261ab3344df750bd2  rom00.bin
e6142ac2ddb50c90bf1afd03ee2d2741abde8b76  rom01.bin
322b9c6ca5cb7bc41a55c7874838e601ef50644e  rom02.bin
b152186577abf86a7fb535cd63985f2a67e154b9  rom03.bin
fe7458758d26fabfcca34e791fe2425104830b7b  rom04.bin
448caf0cc30de483d876c31785c8bb27305860b8  rom05.bin
40fbd51718a830e3f374843990522e29508376fd  rom06.bin
5f16e47eeeb9c153bb95c6d6e3af276576b8274e  rom07.bin
8556d64ddd89191c9dc048280e384f9146d81a16  rom08.bin
ca149134a819fa52591ae1733270f8b3c811a18a  rom09.bin
70cac20d4f01b5b2fdd76837659bc4947a1ebd21  rom0a.bin
154d6223e8e750fcbffdb069215fee9492685747  rom0b.bin
5b2ad8e36354f448fe01acba1d2f69630de345a7  rom0c.bin
0f8dfc759ed17f2b0acc1dc4912e881b1f0f65aa  rom0d.bin
8145728d87ea5a5e29c0e98c3d2d4278b1070359  rom0e.bin
296fb6fa3921822c3458acde0962c3a25cb19a1e  rom0f.bin
2149827f9a2eb879756b3da609e17fc5b1c9bd78  rom10.bin
eda1192a75e4cfb50c0ac058f230a84cbfe67d51  rom11.bin
50a5defdeb4da9b2eac196816559056fc55e1dca  rom12.bin
4ce43553fb15c0ca866e9582a3ef8dc22a2795b4  rom13.bin
d2c24401eea5e56268ef6eadcc612c8bbaa3342a  rom14.bin
bf27baeaf208628fbe3c959d623cc08de21cf9f8  rom15.bin
```

To check: `cd roms && shasum -a 1 -c SHA1SUMS` (the same list).
