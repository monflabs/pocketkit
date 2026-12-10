// The PC-G850V(S) target: what a project gets, and how its programs are built, tested, run and
// deployed. The commands reach it only through this module (the interface is in ../index.mjs).
import fs from "node:fs";
import path from "node:path";
import { PKG, walk, exists, hex4, parseHex, fail, rel, mkdirp } from "../../core/util.mjs";
import { build as buildProgram, isForth, PKFORTH_TARGET } from "./build.mjs";
import { testAsm, testForth } from "./testrun.mjs";
import { art as lcdArt } from "./screen.mjs";
import { ensureRom, romDir, romOk } from "./rom.mjs";
import { ensureSnapshots, snapDir } from "./rt850.mjs";
import { keys as keyCodes } from "./keys.mjs";
import * as g800 from "./g800.mjs";
import { isBasic, buildBasic, testBasic, programRam, programIn, listing, sourceOf, fromSerial } from "./basic.mjs";
import { parseIhex } from "../../core/ihex.mjs";

export const name = "g850";
export const title = "Sharp PC-G850V / PC-G850VS";
export const RES = path.join(PKG, "resources", "g850");
export const KIT = path.join(RES, "Sharp-PC-G850VS");
const TPL = path.join(PKG, "templates", "g850");

export const langs = { forth: ".fs", asm: ".asm", basic: ".bas" };   // pocket new --lang, pocket add
export const defaults = { lang: "forth", org: "0100", testUser: "3FFF", runUser: "3FFF" };
export const pkforthTarget = PKFORTH_TARGET;
export const tools = ["pkforth", "z80asm", "rt850", "g800"];     // what pocket doctor checks
export const tester = "rt850";                                  // where pocket test runs programs
export const screenCols = 24;
export const docsDir = path.join(RES, "docs", "g850");           // for pocket ref
export const projectDocs = ".pocket/docs/g850";

/** The target's part of a new pocket.json. */
export function config() {
    return { org: defaults.org, pkforth: [], z80asm: [], test: { user: defaults.testUser }, run: { user: defaults.runUser },
             serial: { port: null, baud: 1200, flow: true } };
}

/** What pocket new prints after creating a project. */
export function nextSteps(dir, main, cmd = "pocket") {
    const pad = (s) => s.padEnd(cmd.length + 14);
    let out = `\nNext:\n  cd ${dir}\n  ${pad(cmd + " setup")}# once per computer: the ROM image and the emulator\n` +
              `  ${pad(cmd + " test")}# build ${main} and run its test on the real ROM\n  ${pad(cmd + " run")}# open it in g800`;
    if (cmd.startsWith("npx @pocketkit/cli"))
        out += `\n\nnpx runs pocket without installing a command: type "${cmd}" where the docs say "pocket",\n` +
               `or install the pocket command once with: npm install -g @pocketkit/cli`;
    return out;
}

const read = (p) => fs.readFileSync(p);

/** The files a project gets, by group: [{ to, data }]. Paths use "/". */
export function files(groups = ["inc", "docs", "agents"]) {
    const out = [];
    if (groups.includes("inc"))
        for (const f of fs.readdirSync(path.join(KIT, "inc"))) out.push({ to: `inc/${f}`, data: read(path.join(KIT, "inc", f)) });
    if (groups.includes("docs"))
        for (const f of walk(RES)) out.push({ to: `.pocket/${f}`, data: read(path.join(RES, f)) });
    if (groups.includes("agents")) {
        out.push({ to: "AGENTS.md", data: read(path.join(TPL, "AGENTS.md")) });
        out.push({ to: "CLAUDE.md", data: read(path.join(TPL, "CLAUDE.md")) });
        for (const f of walk(path.join(TPL, "skills"))) out.push({ to: `.claude/skills/${f}`, data: read(path.join(TPL, "skills", f)) });
    }
    return out;
}

/** A new source file from the template, for NAME. */
export function source(lang, nameOf, file) {
    const t = fs.readFileSync(path.join(TPL, "main" + langs[lang]), "utf8");
    return t.replaceAll("{{NAME}}", nameOf).replaceAll("{{FILE}}", file)
            .replaceAll("{{UNAME}}", nameOf.toUpperCase().replace(/[^A-Z0-9 ]/g, " ").slice(0, 13).trimEnd());
}

export function gitignore() { return fs.readFileSync(path.join(TPL, "gitignore")); }

/** The kit's examples: [{ name, lang, path, summary }]. */
export function examples() {
    const out = [];
    for (const [lang, dir, ext] of [["forth", "forth", ".fs"], ["asm", "asm", ".asm"], ["basic", "basic", ".bas"]]) {
        const d = path.join(KIT, "examples", dir);
        if (!exists(d)) continue;
        for (const f of fs.readdirSync(d).filter((x) => x.endsWith(ext)).sort())
            out.push({ name: f.slice(0, -ext.length), lang, path: path.join(d, f), summary: summary(path.join(d, f)) });
    }
    return out;
}

/** The first line of a file's header comment, without its program name (as play.py shows it). */
function summary(p) {
    for (const line of fs.readFileSync(p, "utf8").split("\n")) {
        const m = /^\s*(\\|;|')\s*(.*\S)/.exec(line);
        if (m && !m[2].startsWith("@")) return /\.(fs|bas)$/.test(p) ? m[2].replace(/^[A-Z0-9_!-]+:\s*/, "") : m[2];
    }
    return "";
}

/** The folders searched for include files: the project's inc/, then the kit's. */
export function incDirs(p) {
    return [...(p && exists(p.file("inc")) ? [p.file("inc")] : []), path.join(KIT, "inc")];
}

/** Build src into outDir/NAME.{bin,hex,txt} (and .asm from Forth); returns the result and what to print. */
export function build(src, { project, org, extra = [], outDir }) {
    if (isBasic(src)) {
        if (extra.length) fail(`unknown option ${extra[0]} (pkforth's options go with a .fs source)`);
        const r = buildBasic(src, { outDir });
        const b = rel(r.base);
        r.lines = [`${r.name}: ${r.count} lines, ${r.data.length} bytes as a BASIC program (tokenised by the ROM; ${r.free} bytes free on a machine without a USER area)`,
                   `wrote ${b}.bin (the program as BASIC stores it), ${b}.txt (the text TEXT > Sio > Load receives)`];
        if (r.asked) r.lines.push("on the machine, Basic<-text will ask TEXT DELETE OK? (Y): the text and the program do not both fit; Y converts it");
        return r;
    }
    const r = buildProgram(src, { org: parseHex(org || project?.cfg.org || defaults.org), extra, incDirs: incDirs(project), project, outDir });
    const b = rel(r.base);
    r.lines = [`${r.name}: ${r.data.length} bytes, ${hex4(r.org)}h-${hex4(r.end)}h`,
               `wrote ${b}.bin, ${b}.hex, ${b}.txt${r.forth ? `, ${b}.asm` : ""}`,
               `on the machine: MON, then USER${hex4(r.userEnd)} (or larger), then load, then G${r.org.toString(16).toUpperCase()}`];
    if (r.forth) r.lines.push(`(this includes ${r.stacks} bytes for pkforth's stacks; a program that uses files, CIRCLE or PAINT also needs BASIC's free memory above the USER area)`);
    return r;
}

/** Test src on rt850: { fails, screen, lcd, regsLine, size, states }. user: the USER area's end, for Forth. */
export function test(src, { project, user, extra = [], outDir }) {
    mkdirp(outDir);
    if (isBasic(src)) return testBasic(src, { outDir });
    return isForth(src)
        ? testForth(src, { project, extra, userEnd: parseHex(user || project?.cfg.test?.user || defaults.testUser), incDirs: incDirs(project), outDir })
        : testAsm(src, { project, incDirs: incDirs(project), outDir });
}

/** The LCD as text art (pocket test -a). */
export function art(lcd) { return lcdArt(lcd); }

/** Open src in g800, the emulator with a window. */
export async function run(src, { project, user, noRun, buildDir }) {
    const runDir = path.join(buildDir, "run");
    if (isBasic(src)) return runBasic(src, { noRun, runDir });
    const r = build(src, { project, org: "0100", outDir: runDir });
    const end = Math.max(parseHex(user || project?.cfg.run?.user || defaults.runUser), r.userEnd);
    if (end > 0x75ff) fail(`${r.name} needs USER${hex4(r.userEnd)}: more than the machine has (USER75FF)`);
    const { g800: exe } = g800.prepare(r.data, end, runDir);
    console.log(`${r.name}: ${r.data.length} bytes at 0100h-${hex4(r.end)}h, in a PC-G850VS with MON USER${hex4(end)} done.`);
    console.log("In g800:\n  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N: Y erases the program.\n" +
                "  2. Type MON and RETURN, then G100 and RETURN.\nG100 runs it again. F9 is BREAK, Home is CLS. Close the window to quit.");
    if (noRun) { console.log(`(--no-run: g800's settings and memory are in ${rel(runDir)})`); return 0; }
    return g800.launch(exe, runDir);
}

/**
 * A BASIC program in g800: the machine in RUN mode with the program in memory. g800 saves its RAM
 * when its window closes; a program changed there is listed (by the ROM, in rt850) into
 * build/run/NAME.bas.
 */
async function runBasic(src, { noRun, runDir }) {
    const r = buildBasic(src, { outDir: runDir });
    const { g800: exe, ramFile } = g800.prepareRam(programRam(r.data), runDir);
    console.log(`${r.name}: ${r.count} lines, ${r.data.length} bytes, in the BASIC memory of a PC-G850VS in RUN mode.`);
    console.log("In g800:\n  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N: Y erases the program.\n" +
                "  2. Type RUN and RETURN. The BASIC key switches to PRO mode, to change the program.\n" +
                "F9 is BREAK, Home is CLS. Close the window to quit: a changed program is saved in build/run.");
    if (noRun) { console.log(`(--no-run: g800's settings and memory are in ${rel(runDir)})`); return 0; }
    const code = await g800.launch(exe, runDir);
    let ram;
    try {
        ram = Buffer.alloc(0x8000);
        for (const [a, v] of parseIhex(fs.readFileSync(ramFile, "latin1"))) if (a < 0x8000) ram[a] = v;
    } catch { return code; }
    const now = programIn(ram);
    if (!now) { console.log("g800's memory has no BASIC program now: nothing saved."); return code; }
    if (now.equals(r.data)) { console.log("The program was not changed in g800."); return code; }
    const out = path.join(runDir, r.name + ".bas");
    fs.writeFileSync(out, sourceOf(listing(now)));
    console.log(`The program was changed in g800: saved as ${rel(out)} (copy what you want to keep into ${rel(src)}).`);
    return code;
}

/** The steps to load a built program on the machine; the file pocket deploy sends over serial. */
export function deploy(r, { arg = "", baud, flow }) {
    if (r.basic) return deployBasic(r, { arg, baud, flow });
    const g = r.org.toString(16).toUpperCase();
    return {
        file: r.base + ".hex",
        after: Buffer.from([0x1a]),     // the end-of-file byte (78EFh): the monitor's R ends only there (tested in rt850)
        // R stores each record before it reads the line again: 45600 T-states (5.7 ms) after the LF,
        // longer than the gap before the next byte (measured in rt850). A record sent too soon loses
        // its first byte, and R stops with I/O DEVICE ERROR (seen on a PC-G850VS).
        linePause: 20,
        steps: `
On the PC-G850V(S):
  1. Type MON (RETURN), then USER${hex4(r.userEnd)} (RETURN): this reserves the memory.
  2. Load the program, either way:
     a. serial cable: type R (RETURN) on the machine, then run
          pocket deploy${arg ? " " + arg : ""} --port PORT${baud !== 1200 ? " --baud " + baud : ""}
        (the machine's TEXT > SIO settings: ${baud} baud, 8 bits, no parity, 1 stop bit, flow ${flow ? "RS/CS" : "none"})
     b. by hand: type S${g} (RETURN), then the bytes of ${rel(r.base)}.txt; check each block with D.
  3. Start it: G${g} (RETURN) in the monitor, or CALL &H${g} from BASIC.`,
        sending: "start R on the machine first.",
        sent: "The machine shows the address range it loaded, then the * prompt.",
    };
}

const sioSettings = (baud, flow) =>
    `the machine's TEXT > Sio > Format settings: ${baud} baud, 8 data bits, 1 stop bit, no parity, end of line CR LF,\n` +
    `     end of file 1A, line number yes, flow ${flow ? "RS/CS" : "none"}`;

function deployBasic(r, { arg, baud, flow }) {
    return {
        file: r.base + ".txt",
        steps: `
On the PC-G850V(S), with the serial cable (${sioSettings(baud, flow)}):
  1. Press TEXT, then S (Sio), then L (Load): it shows --- RECEIVING ---.
  2. Run  pocket deploy${arg ? " " + arg : ""} --port PORT${baud !== 1200 ? " --baud " + baud : ""}
     (the TEXT area is replaced by the program's ${r.count} lines; the machine goes back to the SIO menu).
  3. Press TEXT, then B (Basic), then B (Basic<-text): the text becomes the BASIC program.
     If it asks BASIC DELETE OK? (Y), Y replaces the program in memory.${r.asked ? "\n     If it asks TEXT DELETE OK? (Y), Y lets it convert: the text and the program do not both fit." : ""}
  4. Press BASIC, then type RUN (RETURN).`,
        sending: "start Load on the machine first.",
        sent: "When the machine is back in the SIO menu, press TEXT, B, B (still --- RECEIVING ---: nothing usable arrived; hold BREAK).",
    };
}

/** The steps to send a BASIC program from the machine, for pocket receive; and the received text as a source. */
export function receive({ baud, flow }) {
    return {
        steps: `
On the PC-G850V(S), with the serial cable (${sioSettings(baud, flow)}):
  1. Press TEXT, then B (Basic), then T (Text<-basic): the BASIC program becomes text.
     If it asks TEXT DELETE OK? (Y), Y replaces the TEXT area (the editor's lines).
  2. Press TEXT, then S (Sio), then S (Save) once pocket is waiting: it shows --- SENDING ---.`,
        source: (buf) => fromSerial(buf),
    };
}

/** pocket setup: the ROM image and rt850's snapshots. */
export async function setup(opts = {}) {
    console.log(`ROM image: ${await ensureRom(console.log, { own: opts.ownMachine })} (${romDir()})`);
    console.log(`snapshots: ${ensureSnapshots()}`);
    console.log("ready: pocket test runs programs on the real ROM.");
}

/** pocket doctor's checks of the machine's own files: [{ ok, what, detail }]. */
export function checks() {
    let snaps = false;
    try { snaps = exists(path.join(snapDir(), "user.ram")); } catch { /* rt850 missing */ }
    return [{ ok: romOk(), what: "ROM image", detail: romOk() ? romDir() : "missing: pocket setup" },
            { ok: snaps, what: "RAM snapshots", detail: snaps ? snapDir() : "missing: pocket setup" }];
}

/** The key codes that type text, for test lines. */
export function keys(text) { return keyCodes(text); }
