import test from "node:test";
import assert from "node:assert/strict";
import { ihex, typein, parseIhex } from "../src/core/ihex.mjs";
import { stackBytes } from "../src/targets/g850/build.mjs";
import { parseAsm, parseForth, selectExpects } from "../src/targets/g850/directives.mjs";
import { parseHex, parseNum, VERSION } from "../src/core/util.mjs";
import { REPO, findTool } from "../src/core/tools.mjs";
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";

test("Intel HEX: records, checksums, end record, CR LF", () => {
    const h = ihex(Buffer.from([0x21, 0x00, 0x01, 0xc9]), 0x100);
    assert.equal(h, ":04010000210001C910\r\n:00000001FF\r\n");
    assert.deepEqual([...parseIhex(h)], [[0x100, 0x21], [0x101, 0], [0x102, 1], [0x103, 0xc9]]);
});

test("type-in listing: 8 bytes a line, D checksum per 16-byte block", () => {
    const t = typein(Buffer.from([1, 2, 3]), 0x100);
    assert.equal(t, "0100: 01 02 03\n      D0100 checksum 06 (these 3 bytes only; D adds the rest of the block)\n");
});

test("stack bytes: pkforth's defaults and options", () => {
    assert.equal(stackBytes([]), 386);
    assert.equal(stackBytes(["--dstack", "0x200", "--float", "bcd", "--fstack", "4"]), 512 + 128 + 32 + 2);
    assert.equal(stackBytes(["--float", "f32-stack", "--fstack", "4"]), 256 + 128 + 2);
    assert.equal(stackBytes(["--rstack", "80h", "--float", "bcd"]), 256 + 128 + 128 + 2);
});

test("numbers", () => {
    assert.equal(parseHex("0BFF1h"), 0xbff1);
    assert.equal(parseHex("0x100"), 0x100);
    assert.equal(parseNum("$7B00"), 0x7b00);
    assert.equal(parseNum("256"), 256);
});

test("directives of both languages", () => {
    const a = parseAsm('; @expect text 0 "HI"\n; @keys 09 28\n; @setup keybusy 100\n; @timer\n; @max 8000000\n');
    assert.deepEqual(a.expect, ['text 0 "HI"']);
    assert.deepEqual(a.keys, ["09", "28"]);
    assert.equal(a.timer, true);
    assert.equal(a.max, "8000000");
    const f = parseForth('\\ setup keys 2C 28\n\\ expect text 1 "144"\n\\ pkforth --size\n\\ error undefined\n');
    assert.deepEqual(f.setup, ["keys 2C 28"]);
    assert.deepEqual(f.pkforth, ["--size"]);
    assert.equal(f.error, true);
    assert.deepEqual(f.messages, ["undefined"]);
});

test("pkforth has the CLI's version (scripts/platforms.mjs writes it)", () => {
    if (REPO) {
        const h = fs.readFileSync(path.join(REPO, "pkforth", "src", "version.h"), "utf8");
        assert.equal(h.match(/PKFORTH_VERSION "([^"]*)"/)[1], VERSION, "pkforth/src/version.h: run node scripts/platforms.mjs");
    }
    const t = findTool("pkforth");
    if (t) assert.equal(spawnSync(t.path, ["--version"], { encoding: "utf8" }).stdout.trim(), `pkforth ${VERSION}`,
                        `${t.path} is another version: rebuild it (python3 scripts/build_native.py pkforth)`);
});

test("deploy of a HEX file: the end-of-file byte and a pause after each record, for the monitor's R", async () => {
    const g850 = await import("../src/targets/g850/index.mjs");
    const d = g850.deploy({ base: "build/x", org: 0x100, userEnd: 0x1ff }, { baud: 1200, flow: true });
    assert.deepEqual([...d.after], [0x1a]);
    assert.ok(d.linePause >= 10, "R needs 5.7 ms after each record");
});

test("pocket new's next steps: the command as the user typed it, and how to install it after npx", async () => {
    const g850 = await import("../src/targets/g850/index.mjs");
    assert.match(g850.nextSteps("hello", "src/main.fs"), /^  pocket test +# build src\/main.fs/m);
    const npx = g850.nextSteps("hello", "src/main.fs", "npx @pocketkit/cli");
    assert.match(npx, /^  npx @pocketkit\/cli setup +#/m);
    assert.match(npx, /npm install -g @pocketkit\/cli/);
    assert.doesNotMatch(g850.nextSteps("hello", "src/main.fs", "npx pocket"), /npm install -g/);
});

test("expect qualifiers: cells=, endian=, cpu= as pkforth's tests use them, for the PC-G850's Z80", () => {
    const got = selectExpects([
        'text 0 "16-bit"', 'cells=24,32 text 0 "wide"', 'cells=16 endian=little text 1 "LE"', 'text 1 "plain"',
        "cpu=z80 size-max 900", "cpu=ez80 size-max 1100", 'endian=big text 2 "BE"', 'text 2 "two"',
    ]);
    assert.deepEqual(got, ['text 0 "16-bit"', 'text 1 "LE"', "size-max 900", 'text 2 "two"']);
    assert.throws(() => selectExpects(["cells=x text 0 \"a\""]), /bad qualifier cells=x/);
});

test("\\ family: a test of another processor family is not for the PC-G850", () => {
    assert.equal(parseForth("\\ family 8086\n: MAIN ;\n").otherFamily, true);
    assert.equal(parseForth("\\ family z80\n: MAIN ;\n").otherFamily, false);
    assert.equal(parseForth(": MAIN ;\n").otherFamily, false);
});
