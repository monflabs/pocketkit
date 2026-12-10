// BASIC programs: the .bas parser and the serial text; then, with the native tools, a BASIC project,
// the kit's BASIC examples, the serial transfer both ways against the ROM's own TEXT > Sio code
// (rt850 emulates the 11-pin port), and pocket run reading a changed program back from g800.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { TMP, pocket } from "./helpers.mjs";
import { REPO, findTool } from "../src/core/tools.mjs";
import { parseBasic, serialText, fromSerial, tokenise, listing, sourceOf } from "../src/targets/g850/basic.mjs";
import { rt850, ensureSnapshots, dumps } from "../src/targets/g850/rt850.mjs";
import { keys } from "../src/targets/g850/keys.mjs";

const haveTools = ["pkforth", "z80asm", "rt850"].every((t) => findTool(t));
const skip = !haveTools && "the native tools are not here";
const SRC = `' a comment, and a test line
' @expect text 2 "HI"
' @type 12

10 PRINT "HI"
20  INPUT A\t:END
`;

test("BASIC source: numbered lines, pocket's own lines, the directives", () => {
    const { lines, spec } = parseBasic(SRC);
    assert.deepEqual(lines.map((l) => [l.num, l.text, l.at]), [[10, 'PRINT "HI"', 5], [20, "INPUT A :END", 6]]);
    assert.deepEqual(spec.expect, ['text 2 "HI"']);
    assert.deepEqual(spec.keys, [{ type: "12" }]);              // typed, then RETURN, when run
    assert.equal(spec.maxGiven, undefined);
    for (const [src, msg] of [["20 A=1\n10 B=2\n", /must go up/], ["10\n", /empty/], ["PRINT 1\n", /not a numbered line/],
                              ["10 1\n", /starts with a digit/], ["70000 A=1\n", /1 to 65279/], ["10 A$=\"é\"\n", /ASCII/],
                              ["' @nope\n10 A=1\n", /unknown directive/], ["' only comments\n", /no numbered lines/]])
        assert.throws(() => parseBasic(src, "x.bas"), msg, src);
});

test("BASIC serial text: what TEXT > Sio > Load takes, and what Save sends back", () => {
    const { lines } = parseBasic(SRC);
    assert.equal(serialText(lines).toString("latin1"), '10PRINT "HI"\r\n20INPUT A :END\r\n\x1a');
    // Save writes the number and the stored text with nothing between; a space is put back
    assert.equal(fromSerial(Buffer.from('10PRINT "HI"\r\n20 INPUT A\r\n\x1aJUNK')), '10 PRINT "HI"\n20 INPUT A\n');
    assert.equal(fromSerial(Buffer.from("10A=1\n\n20B=2")), "10 A=1\n20 B=2\n");
});

test("a BASIC project: new, test, add, examples", { skip, timeout: 600000 }, () => {
    let r = pocket(["new", "bas", "--lang", "basic", "--no-git", "--no-agents"]);
    assert.equal(r.status, 0, r.out);
    const root = path.join(TMP, "bas");
    assert.ok(fs.existsSync(path.join(root, "src", "main.bas")));
    { const x = pocket(["setup", "--own-machine"], root); assert.equal(x.status, 0, x.out); }
    r = pocket(["test", "-v"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /\|N\? 12 +\|/);
    r = pocket(["build"], root);
    assert.match(r.out, /main: 3 lines, \d+ bytes as a BASIC program/);
    assert.equal(fs.readFileSync(path.join(root, "build", "main.txt"), "latin1"), '10INPUT "N? ";N\r\n20PRINT N*N\r\n30END\r\n\x1a');
    { const x = pocket(["add", "two"], root); assert.equal(x.status, 0, x.out); }           // the main file's language
    assert.ok(fs.existsSync(path.join(root, "src", "two.bas")));
    const list = pocket(["examples", "list", "--basic"], root).out;
    assert.match(list, /^BASIC programs:\n/);
    for (const name of ["primes", "lines", "hanoi", "alcatraz"]) assert.match(list, new RegExp(`^  ${name} `, "m"));
    { const x = pocket(["examples", "add", "primes"], root); assert.equal(x.status, 0, x.out); }
    r = pocket(["test"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /3\/3 passed/);
    // a BASIC error fails the test; a program that never stops fails it unless @max is given
    fs.writeFileSync(path.join(root, "src", "err.bas"), "10 A=1/0\n");
    assert.match(pocket(["test", "src/err.bas"], root).out, /BASIC stopped: ERROR 21 IN 10/);
    fs.writeFileSync(path.join(root, "src", "loop.bas"), "10 GOTO 10\n");
    r = pocket(["test", "src/loop.bas"], root);
    assert.match(r.out, /still running/);
    fs.writeFileSync(path.join(root, "src", "loop.bas"), "' @max 2000000\n10 GOTO 10\n");
    { const x = pocket(["test", "src/loop.bas"], root); assert.equal(x.status, 0, x.out); }
    // deploy and receive without a port: the machine's steps, nothing sent
    assert.match(pocket(["deploy"], root).out, /TEXT, then S \(Sio\), then L \(Load\)[\s\S]*B \(Basic<-text\)/);
    r = pocket(["receive", "got.bas"], root);
    assert.match(r.out, /T \(Text<-basic\)[\s\S]*S \(Save\)[\s\S]*nothing was received/);
});

test("the kit's BASIC examples pass", { skip: (!REPO && "not in the repository") || skip, timeout: 600000 }, () => {
    const dir = path.join(REPO, "Sharp-PC-G850VS", "examples", "basic");
    const files = fs.readdirSync(dir).filter((f) => f.endsWith(".bas")).map((f) => path.join(dir, f));
    const r = pocket(["test", ...files], path.join(TMP, "bas"));
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, new RegExp(`${files.length}/${files.length} passed`));
});

test("serial both ways, against the ROM's TEXT > Sio code", { skip, timeout: 600000 }, () => {
    const prog = '10 FOR I=1 TO 3\n20 PRINT "HI";I*2\n30 NEXT I\n40 GOTO 60\n50 E=5:PRINT "NO"\n60 END\n';
    const { lines } = parseBasic(prog);
    const dir = ensureSnapshots();
    fs.writeFileSync(path.join(dir, "tmp-sent.txt"), serialText(lines));
    const K = (t) => keys(t);
    // what pocket deploy sends, received by Sio > Load and converted by Basic<-text; then converted
    // back by Text<-basic and sent by Sio > Save
    const out = rt850(["load booted.ram", "w 7964 00", "sioin tmp-sent.txt", "jump BD48 800000",
                       `keys 1A ${K("S")} ${K("L")} 1A ${K("B")} ${K("B")}`, "cont 80000000", "r 79E1 4", "r 0100 400",
                       "sio 1", `keys 1A ${K("B")} ${K("T")} ${K("Y")} 1A ${K("S")} ${K("S")}`, "cont 80000000", "sioout tmp-saved.txt"], dir);
    const mem = dumps(out), p = mem[0x79e1];
    assert.ok(p && mem[0x100], out.slice(-1500));
    const ram = mem[0x100];
    const machine = ram.subarray((p[0] | (p[1] << 8)) + 1 - 0x100, (p[2] | (p[3] << 8)) - 0x100);
    assert.deepEqual(machine, tokenise(lines).program, "the machine's program is the one pocket builds");
    const saved = fs.readFileSync(path.join(dir, "tmp-saved.txt"));
    assert.equal(fromSerial(saved), prog, "what Save sends gives the source back");
    assert.equal(sourceOf(listing(machine)), prog);
    for (const f of ["tmp-sent.txt", "tmp-saved.txt"]) fs.rmSync(path.join(dir, f));
});

test("pocket run: a program changed in g800 is listed into build/run", { skip: (process.platform === "win32" && "the stand-in g800 is a script") || skip }, () => {
    const root = path.join(TMP, "bas");
    // a stand-in for g800: replaces the program in its RAM file by another one, as an edit would
    const fake = path.join(TMP, "fakeg800");
    fs.mkdirSync(fake, { recursive: true });
    fs.writeFileSync(path.join(fake, "g800config.en"), "machine\tPC-G850V\n");
    fs.writeFileSync(path.join(fake, "g800"), `#!${process.execPath}
const fs = require("fs");
const ramPath = /^ram_path\\t(.*)$/m.exec(fs.readFileSync(".g800config", "latin1"))[1];
const ram = Buffer.alloc(0x8000);
for (const l of fs.readFileSync(ramPath, "latin1").split(/\\r?\\n/)) {
    if (!l.startsWith(":")) continue;
    const b = Buffer.from(l.slice(1), "hex");
    if (b[3] === 0) for (let i = 0; i < b[0]; i++) ram[(b[1] << 8 | b[2]) + i] = b[4 + i];
}
if (process.env.FAKE_PROG) {
    const p = fs.readFileSync(process.env.FAKE_PROG), s = ram.readUInt16LE(0x79e1);
    p.copy(ram, s + 1); ram[s + 1 + p.length] = 0xff; ram.writeUInt16LE(s + 1 + p.length, 0x79e3);
}
const out = [];
for (let a = 0x40; a < 0x8000; a += 16) {
    const rec = [16, a >> 8, a & 255, 0, ...ram.subarray(a, a + 16)];
    out.push(":" + Buffer.from([...rec, (-rec.reduce((x, y) => x + y, 0)) & 255]).toString("hex").toUpperCase());
}
fs.writeFileSync(ramPath, out.join("\\r\\n") + "\\r\\n:00000001FF\\r\\n");
`, { mode: 0o755 });
    const env = { ...process.env, POCKET_G800: path.join(fake, "g800") };
    const run = (args, extra = {}) => pocket(args, root, { ...env, ...extra });
    let r = run(["run"]);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /not changed in g800/);
    assert.equal(run(["build", "examples/primes.bas"]).status, 0);
    r = run(["run"], { FAKE_PROG: path.join(root, "build", "primes.bin") });
    assert.match(r.out, /changed in g800: saved as build\/run\/main\.bas/);
    assert.match(fs.readFileSync(path.join(root, "build", "run", "main.bas"), "utf8"), /^10 CLS\n20 FOR N=2 TO 99\n25 IF N<4 THEN 60\n/);
});
