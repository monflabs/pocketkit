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

export const name = "g850";
export const title = "Sharp PC-G850V / PC-G850VS";
export const RES = path.join(PKG, "resources", "g850");
export const KIT = path.join(RES, "Sharp-PC-G850VS");
const TPL = path.join(PKG, "templates", "g850");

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
export function nextSteps(dir, main) {
    return `\nNext:\n  cd ${dir}\n  pocket setup        # once per computer: the ROM image and the emulator\n` +
           `  pocket test         # build ${main} and run its test on the real ROM\n  pocket run          # open it in g800`;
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
    const t = fs.readFileSync(path.join(TPL, lang === "asm" ? "main.asm" : "main.fs"), "utf8");
    return t.replaceAll("{{NAME}}", nameOf).replaceAll("{{FILE}}", file)
            .replaceAll("{{UNAME}}", nameOf.toUpperCase().replace(/[^A-Z0-9 ]/g, " ").slice(0, 13).trimEnd());
}

export function gitignore() { return fs.readFileSync(path.join(TPL, "gitignore")); }

/** The kit's examples: [{ name, lang, path, summary }]. */
export function examples() {
    const out = [];
    for (const [lang, dir, ext] of [["forth", "forth", ".fs"], ["asm", "asm", ".asm"]]) {
        const d = path.join(KIT, "examples", dir);
        for (const f of fs.readdirSync(d).filter((x) => x.endsWith(ext)).sort())
            out.push({ name: f.slice(0, -ext.length), lang, path: path.join(d, f), summary: summary(path.join(d, f)) });
    }
    return out;
}

/** The first line of a file's header comment, without its program name (as play.py shows it). */
function summary(p) {
    for (const line of fs.readFileSync(p, "utf8").split("\n")) {
        const m = /^\s*(\\|;)\s*(.*\S)/.exec(line);
        if (m && !m[2].startsWith("@")) return p.endsWith(".fs") ? m[2].replace(/^[A-Z0-9_]+:\s*/, "") : m[2];
    }
    return "";
}

/** The folders searched for include files: the project's inc/, then the kit's. */
export function incDirs(p) {
    return [...(p && exists(p.file("inc")) ? [p.file("inc")] : []), path.join(KIT, "inc")];
}

/** Build src into outDir/NAME.{bin,hex,txt} (and .asm from Forth); returns the result and what to print. */
export function build(src, { project, org, extra = [], outDir }) {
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
    return isForth(src)
        ? testForth(src, { project, extra, userEnd: parseHex(user || project?.cfg.test?.user || defaults.testUser), incDirs: incDirs(project), outDir })
        : testAsm(src, { project, incDirs: incDirs(project), outDir });
}

/** The LCD as text art (pocket test -a). */
export function art(lcd) { return lcdArt(lcd); }

/** Open src in g800, the emulator with a window. */
export async function run(src, { project, user, noRun, buildDir }) {
    const runDir = path.join(buildDir, "run");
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

/** The steps to load a built program on the machine; the file pocket deploy sends over serial. */
export function deploy(r, { arg = "", baud, flow }) {
    const g = r.org.toString(16).toUpperCase();
    return {
        file: r.base + ".hex",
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
