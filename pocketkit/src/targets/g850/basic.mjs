// BASIC programs: a .bas source is the program as text, one numbered line per line ("10 PRINT A").
// Lines that start with ' (and blank lines) are pocket's: comments and test directives
// ("' @expect text 2 \"HI\""); they never reach the machine.
//
// Everything that turns text into a program, or a program into text, is done by the ROM itself in
// rt850, as on the machine: TXT2BAS (BD9Fh) is TEXT > Basic > Basic<-text, BAS2TXT (BDA5h) is
// Text<-basic (guide 6.3). Over serial, a line is its number then its text, CR LF, and 1Ah ends the
// file. TEXT > Sio > Load keeps everything after the digits, a space too (which Basic<-text then
// keeps in the program), and Save writes the number and the text with nothing between (tested in
// rt850): so pocket sends "10PRINT A", which gives the program typing it would.
import fs from "node:fs";
import path from "node:path";
import { fail, hex4, mkdirp } from "../../core/util.mjs";
import { rt850, file, ensureSnapshots, lcdRows, dumps } from "./rt850.mjs";
import { keys as keyCodes } from "./keys.mjs";
import { ocr, pixel } from "./screen.mjs";

export function isBasic(src) { return /\.bas$/i.test(src); }

const BASSTART = 0x79e1, BASEND = 0x79e3, TEXTSTART = 0x7973, TEXTEND = 0x7975, VARBOTTOM = 0x79fc;
const MAXLINE = 65279;          // the largest line number BASIC accepts
const MAXTEXT = 250;            // characters after the number: what the TEXT editor's line takes

/**
 * Parse a .bas source: { lines: [{ num, text, at }], spec } (at: the source line, from 1).
 * spec: the directives, as for assembly: expect, keys (@keys, and @type: text then RETURN), setup,
 * max (T-states, hex; given: the program may still be running then, and the screen is checked).
 */
export function parseBasic(source, name = "program") {
    const lines = [], spec = { expect: [], keys: [], setup: [], max: "10000000" }, errs = [];
    let last = -1;
    source.replace(/^﻿/, "").split(/\r?\n/).forEach((raw, i) => {
        const at = i + 1, line = raw.replace(/\s+$/, "");
        if (!line.trim()) return;
        const d = /^\s*'\s*@(\w+)\s*(.*?)\s*$/.exec(line);
        if (d) {
            const [, k, v] = d;
            if (k === "expect") spec.expect.push(v);
            else if (k === "keys") spec.keys.push(...v.split(/\s+/).filter(Boolean));
            else if (k === "type") spec.keys.push({ type: /^"(.*)"$/.exec(v)?.[1] ?? v });   // key codes when run
            else if (k === "setup") spec.setup.push(v);
            else if (k === "max") { spec.max = v; spec.maxGiven = true; }
            else errs.push(`${name}:${at}: unknown directive @${k}`);
            return;
        }
        if (/^\s*'/.test(line)) return;                       // a comment
        const m = /^\s*(\d+)\s*(.*)$/.exec(line);
        if (!m) { errs.push(`${name}:${at}: not a numbered line (a line of pocket's own starts with ')`); return; }
        const num = +m[1], text = m[2].replace(/\t/g, " ");
        if (num < 1 || num > MAXLINE) errs.push(`${name}:${at}: line number ${m[1]}: 1 to ${MAXLINE}`);
        else if (num <= last) errs.push(`${name}:${at}: line ${num} after line ${last}: the numbers must go up`);
        if (!text) errs.push(`${name}:${at}: line ${num} is empty`);
        else if (/^[0-9]/.test(text)) errs.push(`${name}:${at}: line ${num} starts with a digit: no statement does`);
        if (text.length > MAXTEXT) errs.push(`${name}:${at}: line ${num} is longer than ${MAXTEXT} characters`);
        const bad = [...text].find((c) => c < " " || c > "~");
        if (bad) errs.push(`${name}:${at}: character ${JSON.stringify(bad)} (U+${bad.codePointAt(0).toString(16).toUpperCase().padStart(4, "0")}) is not one the machine has: use ASCII`);
        last = Math.max(last, num);
        lines.push({ num, text, at });
    });
    if (errs.length) fail(errs.join("\n"));
    if (!lines.length) fail(`${name}: no numbered lines`);
    return { lines, spec };
}

/** The program as TEXT > Sio > Load receives it: number and text, CR LF, per line; then 1Ah. */
export function serialText(lines) {
    return Buffer.from(lines.map((l) => `${l.num}${l.text}\r\n`).join("") + "\x1a", "latin1");
}

/**
 * Text received from TEXT > Sio > Save → a source: "NUMBER TEXT" lines (one space put back after
 * the number, or kept if there was one). CR LF, LF or CR; it ends at 1Ah.
 */
export function fromSerial(buf) {
    let s = Buffer.from(buf).toString("latin1");
    const eof = s.indexOf("\x1a");
    if (eof >= 0) s = s.slice(0, eof);
    return s.split(/\r?\n|\r/).filter((l) => l.trim()).map((l) => l.replace(/^\s*(\d+) ?/, "$1 ").replace(/\s+$/, "")).join("\n") + "\n";
}

const le = (n) => hex4(n).slice(2) + hex4(n).slice(0, 2);
const word = (mem, a) => mem[a] | (mem[a + 1] << 8);

/** The machine after a cold boot (MEMORY CLEAR answered Y): no USER area, no files, no program. */
function bootedRam() {
    return Buffer.from(fs.readFileSync(path.join(ensureSnapshots(), "booted.ram")));
}

/** The lines as the TEXT editor keeps them: [number high, low, length, text..., 0Dh]. */
function textArea(lines) {
    return Buffer.concat(lines.map((l) => {
        const t = Buffer.from(l.text + "\r", "latin1");
        return Buffer.concat([Buffer.from([l.num >> 8, l.num & 255, t.length]), t]);
    }));
}

/** rt850 commands that put bytes at an address (in pieces: rt850 reads lines of up to 4 KB). */
function writes(addr, data) {
    const out = [];
    for (let i = 0; i < data.length; i += 1024) out.push(`w ${hex4(addr + i)} ${data.subarray(i, i + 1024).toString("hex")}`);
    return out;
}

/** Memory dump commands for a range, and the range read back from rt850's output. */
function reads(addr, n) {
    const out = [];
    for (let i = 0; i < n; i += 256) out.push(`r ${hex4(addr + i)} ${Math.min(256, n - i).toString(16)}`);
    return out;
}
function collect(out, addr, n) {
    const mem = dumps(out), parts = [];
    for (let i = 0; i < n; i += 256) parts.push(mem[addr + i] || Buffer.alloc(0));
    return Buffer.concat(parts);
}

/**
 * Tokenise lines with the ROM: they go into the TEXT area of a freshly booted machine, then
 * TXT2BAS converts them, as Basic<-text does. Returns { program, asked }: the program lines as
 * BASIC stores them (without the FFh markers), and whether the ROM had to ask TEXT DELETE OK?
 * (the text and the program did not both fit: the machine asks the same, and Y is the answer).
 */
export function tokenise(lines) {
    const dir = ensureSnapshots(), ram = bootedRam();
    const ts = word(ram, TEXTSTART);                    // the TEXT area's start marker (FFh)
    const text = textArea(lines);
    const area = Buffer.concat([Buffer.from([0xff]), text, Buffer.from([0xff, 0xff, 0xff])]);
    const tend = ts + 1 + text.length;                  // TEXT end marker, then BASIC's two markers
    if (tend + 3 >= word(ram, VARBOTTOM)) fail(`the program's text is ${text.length} bytes: more than the machine's memory`);
    const cmds = ["load booted.ram", "w 7964 00", ...writes(ts, area),
                  `w ${hex4(TEXTEND)} ${le(tend)}`, `w ${hex4(BASSTART)} ${le(tend + 1)}`, `w ${hex4(BASEND)} ${le(tend + 2)}`,
                  `keys ${keyCodes("Y")}`, "bank 1", "call BD9F 40000000", "ports", `r ${hex4(BASSTART)} 4`];
    let out = rt850(cmds, dir);
    const m = /call BD9F: (\w+)/.exec(out);
    if (!m || m[1] !== "returned") fail(`the ROM could not convert the text into a program (${m ? m[1] : "no result"})`);
    const asked = /keysleft=0\b/.test(out);
    const p = dumps(out)[BASSTART];
    const start = (p[0] | (p[1] << 8)) + 1, end = p[2] | (p[3] << 8);
    out = rt850([...cmds.slice(0, -2), ...reads(start, end - start)], dir);
    const program = collect(out, start, end - start);
    if (program.length !== end - start) fail("rt850 did not give the whole program back");
    return { program, asked };
}

/** The program lines of a tokenised program: [{ num, len }], for checks and messages. */
export function programLines(program) {
    const out = [];
    for (let i = 0; i + 3 <= program.length;) {
        const num = (program[i] << 8) | program[i + 1], len = program[i + 2];
        out.push({ num, len });
        i += 3 + len;
    }
    return out;
}

/** A RAM image (0000h-7FFFh, as an rt850 snapshot with its LCD part) holding the program, in RUN mode. */
export function programRam(program) {
    const ram = bootedRam();
    const start = word(ram, BASSTART);
    const end = start + 1 + program.length;
    if (end >= word(ram, VARBOTTOM)) fail(`the program is ${program.length} bytes: more than the machine's memory`);
    ram[start] = 0xff;
    program.copy(ram, start + 1);
    ram[end] = 0xff;
    ram.writeUInt16LE(end, BASEND);
    ram[0x7964] = 0;                                    // no "ALL RESET" blink from the cold boot
    return ram;
}

/** The program in a RAM image (from g800, or rt850), or null if it has none. */
export function programIn(ram) {
    const start = word(ram, BASSTART), end = word(ram, BASEND);
    if (end <= start + 1 || end >= 0x8000) return null;
    return Buffer.from(ram.subarray(start + 1, end));
}

/** The text of a tokenised program, by the ROM's BAS2TXT (Text<-basic): [{ num, text }]. */
export function listing(program) {
    const dir = ensureSnapshots(), ram = programRam(program);
    const snap = path.join(dir, "tmp-list.ram");
    fs.writeFileSync(snap, ram);
    let out = rt850(["load tmp-list.ram", `keys ${keyCodes("Y")}`, "bank 1", "call BDA5 40000000", `r ${hex4(TEXTSTART)} 4`], dir);
    const m = /call BDA5: (\w+)/.exec(out);
    if (!m || m[1] !== "returned") fail(`the ROM could not list the program (${m ? m[1] : "no result"})`);
    const p = dumps(out)[TEXTSTART];
    const ts = p[0] | (p[1] << 8), te = p[2] | (p[3] << 8);
    out = rt850(["load tmp-list.ram", `keys ${keyCodes("Y")}`, "bank 1", "call BDA5 40000000", ...reads(ts, te - ts + 1)], dir);
    fs.rmSync(snap, { force: true });
    const area = collect(out, ts, te - ts + 1), lines = [];
    for (let i = 1; i + 3 <= area.length && area[i] !== 0xff;) {
        const num = (area[i] << 8) | area[i + 1], len = area[i + 2];
        lines.push({ num, text: area.subarray(i + 3, i + 3 + len - 1).toString("latin1").replace(/^ /, "") });
        i += 3 + len;
    }
    return lines;
}

/** The source text of listed lines. */
export function sourceOf(lines) { return lines.map((l) => `${l.num} ${l.text}`).join("\n") + "\n"; }

/**
 * Build a .bas: outDir/NAME.bin (the program as BASIC stores it, tokenised by the ROM) and
 * outDir/NAME.txt (the text TEXT > Sio > Load receives). Returns what pocket build prints.
 */
export function buildBasic(src, { outDir }) {
    const name = path.basename(src).replace(/\.[^.]+$/, "");
    const { lines } = parseBasic(fs.readFileSync(src, "latin1"), path.basename(src));
    const { program, asked } = tokenise(lines);
    const long = programLines(program).find((l) => l.len > 255);
    if (long) fail(`line ${long.num} is too long once tokenised`);
    mkdirp(outDir);
    const base = path.join(outDir, name);
    fs.writeFileSync(base + ".bin", program);
    const text = serialText(lines);
    fs.writeFileSync(base + ".txt", text);
    const free = word(bootedRam(), VARBOTTOM) - word(bootedRam(), BASSTART) - 2;
    return { name, base, basic: true, data: program, text, count: lines.length, asked, free };
}

/** Run a .bas on rt850: RUN in RUN mode, then the @keys; check the @expect lines. */
export function testBasic(src, { outDir }) {
    const { spec } = parseBasic(fs.readFileSync(src, "latin1"), path.basename(src));
    const r = buildBasic(src, { outDir });
    const dir = ensureSnapshots();
    const snap = path.join(outDir, r.name + ".ram");
    fs.writeFileSync(snap, programRam(r.data));
    const mems = spec.expect.map((e) => e.split(/\s+/)).filter((w) => w[0] === "mem")
        .map((w) => [parseInt(w[1], 16), w.slice(2).join("").length / 2]);
    const typed = spec.keys.map((k) => (typeof k === "string" ? k : `${keyCodes(k.type)} 28`));
    const cmds = [`load ${file(snap, dir)}`, ...spec.setup, `keys ${keyCodes("RUN")} 28 ${typed.join(" ")}`,
                  "clrports", `jump BD48 ${spec.max}`, "lcd", "ports"];
    for (const [a, n] of mems) cmds.push(...reads(a, n));
    const out = rt850(cmds, dir);
    const res = { fails: [], screen: [], lcd: [], out, size: r.data.length };
    const m = /jump BD48: (\w+) states=(\d+)/.exec(out);
    if (!m) { res.fails.push("rt850 gave no result: " + out.slice(-300)); return res; }
    res.states = +m[2];
    res.status = m[1] === "HALT" ? "waiting" : "running";
    res.lcd = lcdRows(out).map((x) => x.subarray(0, 144));
    res.screen = ocr(res.lcd);
    if (res.status === "running" && !spec.maxGiven)
        res.fails.push(`still running after ${res.states} T-states: it never ended or waited for a key ` +
                       `(a program that loops on purpose: ' @max N, hex, checks the screen after N T-states)`);
    const left = /keysleft=(\d+)/.exec(out);
    if (left && +left[1] > 0)
        res.fails.push(`${left[1]} of the keys were not used ` + (res.status === "running"
            ? `(@max ${spec.max} came first: each key takes about 30000h T-states)` : "(the program stopped first)"));
    const err = res.screen.find((s) => /\bERROR \d+/.test(s));
    if (err && !spec.expect.some((e) => /ERROR/.test(e))) res.fails.push(`BASIC stopped: ${err.trim()}`);
    const beeps = /beeps=(\d+)/.exec(out);
    for (const e of spec.expect) {
        const w = e.split(/\s+/);
        if (w[0] === "text") {
            const row = +w[1], want = /"(.*)"/.exec(e)?.[1] ?? "", col = /^\d+$/.test(w[2]) ? +w[2] : 0;
            const got = (res.screen[row] || "").slice(col).trimEnd();
            if (got !== want.trimEnd()) res.fails.push(`row ${row}: got ${JSON.stringify(got)}, want ${JSON.stringify(want)}`);
        } else if (w[0] === "mem") {
            const a = parseInt(w[1], 16), want = w.slice(2).join("").toUpperCase();
            const got = collect(out, a, want.length / 2).toString("hex").toUpperCase();
            if (got !== want) res.fails.push(`mem ${w[1]}: got ${got}, want ${want}`);
        } else if (w[0] === "pixel") {
            const got = pixel(res.lcd, +w[1], +w[2]);
            if (got !== +w[3]) res.fails.push(`pixel ${w[1]},${w[2]}: got ${got}, want ${w[3]}`);
        } else if (w[0] === "beeps") { if (!beeps || +beeps[1] === 0) res.fails.push("no beep"); }
        else if (w[0] === "out") {
            if (!new RegExp(`^out ${parseInt(w[1], 16).toString(16).toUpperCase().padStart(2, "0")}:`, "m").test(out)) res.fails.push(`port ${w[1]} never written`);
        } else res.fails.push("unknown expectation: " + e);
    }
    res.regsLine = `${r.count} lines; ${res.status === "waiting" ? "ended, or waiting for a key" : `still running at @max ${spec.max}`}`;
    return res;
}
