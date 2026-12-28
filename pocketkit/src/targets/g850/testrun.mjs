// Testing a program on rt850 with the real ROM, and checking its directives.
// Assembly: as Sharp-PC-G850VS/tools/runex.py runs the guide's examples (MON USER1FFF done).
// Forth: as tools/g850test.py runs a .fs (MON USERxxxx done, 3FFF by default).
import fs from "node:fs";
import path from "node:path";
import { fail, hex4, mkdirp } from "../../core/util.mjs";
import { parseAsm, parseForth } from "./directives.mjs";
import { assemble, asmOptions, assembleForth, compileForth, forthOptions, stackBytes } from "./build.mjs";
import { rt850, file, ensureSnapshots, userSnapshot, lcdRows, dumps } from "./rt850.mjs";
import { ocr, pixel } from "./screen.mjs";

const name = (p) => path.basename(p).replace(/\.[^.]+$/, "");

/** Run an assembly source; returns { fails, screen, lcd, out, status, states, size }. */
export function testAsm(src, { project = null, incDirs, outDir }) {
    const spec = parseAsm(fs.readFileSync(src, "utf8"));
    const bin = path.join(outDir, name(src) + ".bin");
    const data = assemble(src, bin, incDirs, asmOptions(project));
    const dir = ensureSnapshots();
    const cmds = [`load ${spec.snapshot}.ram`, ...spec.setup, `loadbin 0100 ${file(bin, dir)}`];
    if (spec.timer) cmds.push("timer 1");
    if (spec.keys.length) cmds.push("keys " + spec.keys.join(" "));
    cmds.push("clrports", `${spec.jump ? "jump" : "call"} 0100 ${spec.max}`, "lcd", "ports");
    for (const e of spec.expect) {
        const w = e.split(/\s+/);
        if (w[0] === "mem") cmds.push(`r ${w[1]} ${(w.slice(2).join("").length / 2).toString(16)}`);
    }
    const out = rt850(cmds, dir);
    const callm = /(?:call|jump) 0100: (\w+) states=(\d+) AF=(\w+) BC=(\w+) DE=(\w+) HL=(\w+) IX=(\w+) IY=(\w+)/.exec(out);
    const lcd = lcdRows(out);
    const screen = lcd.length ? ocr(lcd) : [];
    const res = { fails: [], screen, lcd, out, size: data.length };
    if (!callm) { res.fails.push(`no call result: ${out.slice(-400)}`); return res; }
    res.status = callm[1];
    res.states = +callm[2];
    const [af, bc, de, hl, ix, iy] = callm.slice(3, 9).map((x) => parseInt(x, 16));
    const regs = { a: af >> 8, f: af & 255, bc, de, hl, ix, iy, b: bc >> 8, c: bc & 255, d: de >> 8, e: de & 255,
                   h: hl >> 8, l: hl & 255, cy: af & 1, z: (af >> 6) & 1 };
    res.regsLine = out.slice(callm.index).split("\n")[0];
    const wantHalt = spec.expect.some((e) => e.trim() === "halt");
    if (wantHalt && res.status !== "HALT") res.fails.push(`expected HALT, got ${res.status}`);
    if (!wantHalt && res.status !== "returned") res.fails.push(`program did not return (${res.status})`);
    const mem = dumps(out);
    for (const e of spec.expect) {
        const w = e.split(/\s+/);
        if (w[0] === "text") checkText(res, e, w);
        else if (w[0] === "mem") {
            const got = (mem[parseInt(w[1], 16)] || Buffer.alloc(0)).toString("hex").toUpperCase();
            const want = w.slice(2).join("").toUpperCase();
            if (got !== want) res.fails.push(`mem ${w[1]}: got ${got}, want ${want}`);
        } else if (w[0] === "reg") {
            if (!(w[1] in regs)) res.fails.push(`unknown register ${w[1]}`);
            else if (regs[w[1]] !== parseInt(w[2], 16)) res.fails.push(`reg ${w[1]}: got ${regs[w[1]].toString(16).toUpperCase()}, want ${w[2]}`);
        } else if (w[0] === "pixel") checkPixel(res, lcd, w);
        else if (w[0] === "out") {
            if (!new RegExp(`^out ${parseInt(w[1], 16).toString(16).toUpperCase().padStart(2, "0")}:`, "m").test(out)) res.fails.push(`port ${w[1]} never written`);
        } else if (w[0] === "beeps") {
            if (/beeps=0\b/.test(out)) res.fails.push("no beep");
        }
    }
    return res;
}

function checkText(res, e, w) {
    const row = +w[1];
    const txt = /"(.*)"/.exec(e)?.[1] ?? "";
    const col = /^\d+$/.test(w[2]) ? +w[2] : 0;
    const got = (res.screen[row] || "").slice(col).trimEnd();
    if (got !== txt.trimEnd()) res.fails.push(`row ${row}: got ${JSON.stringify(got)}, want ${JSON.stringify(txt)}`);
}

function checkPixel(res, lcd, w) {
    const got = pixel(lcd, +w[1], +w[2]);
    if (got !== +w[3]) res.fails.push(`pixel ${w[1]},${w[2]}: got ${got}, want ${w[3]}`);
}

/** Compile, run and check a Forth source. userEnd: the USER area's end (hex number). */
export function testForth(src, { project, extra = [], userEnd = 0x3fff, incDirs, outDir }) {
    const spec = parseForth(fs.readFileSync(src, "utf8"));
    const opts = forthOptions(project, src, extra);
    const fl = opts.lastIndexOf("--float");
    if (spec.otherFamily) return { fails: [], screen: [], lcd: [], skipped: true };
    if (spec.floats.length && !spec.floats.includes(fl >= 0 ? opts[fl + 1] : "f32"))
        return { fails: [], screen: [], lcd: [], skipped: true };   // written for other float formats
    const asm = path.join(outDir, name(src) + ".asm");
    const c = compileForth(src, opts, asm, project ? project.root : path.dirname(src));
    const res = { fails: [], screen: [], lcd: [], out: "" };
    if (spec.error) {
        if (c.ok) res.fails.push("compiled, but a compile error was expected");
        else for (const m of spec.messages) if (!c.stderr.includes(m)) res.fails.push(`no error ${JSON.stringify(m)} in:\n${c.stderr}`);
        res.status = "compile error";
        return res;
    }
    if (!c.ok) { res.fails.push("compile failed:\n" + c.stderr.trim()); return res; }
    const data = assembleForth(asm, path.join(outDir, name(src) + ".bin"));
    res.size = data.length;
    const room = userEnd + 1 - 0x100 - stackBytes(opts);
    if (data.length > room)
        fail(`${name(src)} is ${data.length} bytes: with its stacks it does not fit in USER${hex4(userEnd)} (at most ${room}); use --user`);
    const snap = userSnapshot(userEnd);
    const dir = path.dirname(snap);
    const mems = spec.expect.map((e) => e.split(/\s+/)).filter((w) => w[0] === "mem")
        .map((w) => [parseInt(w[1], 16), w.slice(2).join("").length / 2]);
    // 7964h bit 7 is set in the cold-boot snapshot: the cursor blink would show "ALL RESET".
    const cmds = [`load ${path.basename(snap)}`, "w 7964 00"];
    for (const [a, n] of mems) cmds.push(`w ${hex4(a)} ${"00".repeat(n)}`);      // cleared first: setup may fill them
    cmds.push(...spec.setup, `loadbin 0100 ${file(path.join(outDir, name(src) + ".bin"), dir)}`, "clrports",
              "call 0100 10000000", "lcd", "ports");
    for (const [a, n] of mems) for (let k = a; k < a + n; k += 256) cmds.push(`r ${hex4(k)} ${Math.min(256, a + n - k).toString(16)}`);
    const out = rt850(cmds, dir);
    res.out = out;
    const m = /call 0100: (\w+) states=(\d+)/.exec(out);
    if (!m) { res.fails.push("rt850 gave no result: " + out.slice(-300)); return res; }
    res.status = { returned: "returned", HALT: "halt" }[m[1]] || "timeout";
    res.states = +m[2];
    res.regsLine = out.slice(m.index).split("\n")[0];
    res.lcd = lcdRows(out).map((r) => r.subarray(0, 144));
    res.screen = ocr(res.lcd);
    const wantHalt = spec.expect.some((e) => e.split(/\s+/)[0] === "halt");
    if (wantHalt ? res.status !== "halt" : res.status !== "returned")
        res.fails.push(wantHalt ? `program did not end in HALT (${res.status})` : `program did not return (${res.status})`);
    const mem = dumps(out);
    const ports = new Set([...out.matchAll(/out (\w+): n=(\d+)/g)].map((x) => parseInt(x[1], 16)));
    const beeps = /beeps=(\d+)/.exec(out);
    for (const e of spec.expect) {
        const w = e.split(/\s+/);
        if (w[0] === "text") {
            const before = res.fails.length;
            checkText(res, e, w);
            if (res.fails.length > before) res.fails[res.fails.length - 1] = res.fails[res.fails.length - 1].replace(/^row/, "line");
        } else if (w[0] === "mem") {
            const a = parseInt(w[1], 16), n = w.slice(2).join("").length / 2;
            const parts = [];
            for (let k = a; k < a + n; k += 256) parts.push(mem[k] || Buffer.alloc(0));
            const got = Buffer.concat(parts).toString("hex").toUpperCase(), want = w.slice(2).join("").toUpperCase();
            if (got !== want) res.fails.push(`mem ${w[1]}: got ${got}, want ${want}`);
        } else if (w[0] === "pixel") checkPixel(res, res.lcd, w);
        else if (w[0] === "out") { if (!ports.has(parseInt(w[1], 16))) res.fails.push(`port ${w[1]} was not written`); }
        else if (w[0] === "beeps") { if (!beeps || +beeps[1] === 0) res.fails.push("no beep"); }
        else if (w[0] === "halt") { /* checked above */ }
        else if (w[0] === "size-max") { if (res.size > +w[1]) res.fails.push(`${res.size} bytes, more than ${w[1]}`); }
        else res.fails.push("unknown expectation: " + e);
    }
    return res;
}

export function outDirFor(root) { return mkdirp(path.join(root, "build", "test")); }
