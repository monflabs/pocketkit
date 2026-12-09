// Commands on a program: build, test, run, deploy, ports, watch.
import fs from "node:fs";
import path from "node:path";
import { fail, exists, isFile, parseHex, hex4, rel, mkdirp, walk } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import { target } from "../targets/index.mjs";
import { build, isForth } from "../targets/g850/build.mjs";
import { testAsm, testForth } from "../targets/g850/testrun.mjs";
import { art } from "../targets/g850/screen.mjs";
import * as g800 from "../targets/g850/g800.mjs";
import * as serial from "../targets/g850/serial.mjs";
import { KIT } from "../targets/g850/index.mjs";

/** The project (or none) and the places output and include files go. */
function context() {
    const p = project.maybeLoad();
    const root = p ? p.root : process.cwd();
    const incDirs = [...(p && exists(p.file("inc")) ? [p.file("inc")] : []), path.join(KIT, "inc")];
    return { p, root, incDirs, buildDir: path.join(root, "build") };
}

/** A source named on the command line: a path, or NAME in src/ or examples/; else the project's main. */
function source(ctx, arg) {
    if (!arg) {
        if (!ctx.p) fail("give a .fs or .asm file (or run inside a project, where pocket.json names the main one)");
        return ctx.p.file(ctx.p.cfg.main);
    }
    if (isFile(arg)) return path.resolve(arg);
    for (const dir of ["src", "examples"])
        for (const ext of ["", ".fs", ".asm"]) {
            const f = path.join(ctx.root, dir, arg + ext);
            if (isFile(f)) return f;
        }
    fail(`no file ${arg}`);
}

function orgOf(ctx, opts) { return parseHex(opts.org || ctx.p?.cfg.org || "0100"); }

export function cmdBuild(args, opts, extra) {
    const ctx = context();
    const src = source(ctx, args[0]);
    const r = build(src, { org: orgOf(ctx, opts), extra, incDirs: ctx.incDirs, project: ctx.p, outDir: ctx.buildDir });
    console.log(`${r.name}: ${r.data.length} bytes, ${hex4(r.org)}h-${hex4(r.end)}h`);
    const b = rel(r.base);
    console.log(`wrote ${b}.bin, ${b}.hex, ${b}.txt${r.forth ? `, ${b}.asm` : ""}`);
    console.log(`on the machine: MON, then USER${hex4(r.userEnd)} (or larger), then load, then G${r.org.toString(16).toUpperCase()}`);
    if (r.forth) console.log(`(this includes ${r.stacks} bytes for pkforth's stacks; a program that uses files, CIRCLE or PAINT also needs BASIC's free memory above the USER area)`);
    return r;
}

/** Sources to test when none is named: main, and every source in src/ and examples/ with a test line. */
function testSources(ctx) {
    const out = new Set();
    if (ctx.p) out.add(ctx.p.file(ctx.p.cfg.main));
    for (const dir of ["src", "examples"]) {
        const d = path.join(ctx.root, dir);
        if (!exists(d)) continue;
        for (const f of walk(d)) {
            if (!/\.(fs|asm)$/i.test(f)) continue;
            const text = fs.readFileSync(path.join(d, f), "utf8");
            if (/^\s*;\s*@(expect|keys)\b|^\s*\\\s+(expect|error|setup)\b/m.test(text)) out.add(path.join(d, f));
        }
    }
    return [...out].filter(isFile);
}

export function testOne(ctx, src, opts, extra = []) {
    const outDir = mkdirp(path.join(ctx.buildDir, "test"));
    const user = parseHex(opts.user || ctx.p?.cfg.test?.user || "3FFF");
    return isForth(src)
        ? testForth(src, { project: ctx.p, extra, userEnd: user, incDirs: ctx.incDirs, outDir })
        : testAsm(src, { incDirs: ctx.incDirs, outDir });
}

export function cmdTest(args, opts, extra) {
    const ctx = context();
    const files = args.length ? args.map((a) => source(ctx, a)) : testSources(ctx);
    if (!files.length) fail("nothing to test: give a file, or put test lines in the sources");
    let bad = 0;
    for (const f of files) {
        let res;
        try { res = testOne(ctx, f, opts, extra); }
        catch (e) { res = { fails: [e.message], screen: [] }; }
        console.log((res.fails.length ? "FAIL  " : "ok    ") + rel(f));
        for (const x of res.fails) console.log("      " + x.replace(/\n/g, "\n      "));
        if (opts.verbose && res.screen.length) {
            console.log("  +" + "-".repeat(24) + "+");
            for (const s of res.screen) console.log("  |" + s + "|");
            console.log("  +" + "-".repeat(24) + "+");
            if (res.regsLine) console.log("  " + res.regsLine);
            if (res.size !== undefined) console.log(`  ${res.size} bytes${res.states ? `, ${res.states} T-states (${(res.states / 8e6).toFixed(3)} s at 8 MHz)` : ""}`);
        }
        if (opts.art && res.lcd?.length) console.log(art(res.lcd));
        bad += res.fails.length ? 1 : 0;
    }
    console.log(`${files.length - bad}/${files.length} passed on rt850`);
    if (bad) process.exitCode = 1;
}

export async function cmdRun(args, opts) {
    const ctx = context();
    const src = source(ctx, args[0]);
    const r = build(src, { org: 0x100, incDirs: ctx.incDirs, project: ctx.p, outDir: path.join(ctx.buildDir, "run") });
    const user = Math.max(parseHex(opts.user || ctx.p?.cfg.run?.user || "3FFF"), r.userEnd);
    if (user > 0x75ff) fail(`${r.name} needs USER${hex4(r.userEnd)}: more than the machine has (USER75FF)`);
    const runDir = path.join(ctx.buildDir, "run");
    const { g800: exe } = g800.prepare(r.data, user, runDir);
    console.log(`${r.name}: ${r.data.length} bytes at 0100h-${hex4(r.end)}h, in a PC-G850VS with MON USER${hex4(user)} done.`);
    console.log("In g800:\n  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N: Y erases the program.\n" +
                "  2. Type MON and RETURN, then G100 and RETURN.\nG100 runs it again. F9 is BREAK, Home is CLS. Close the window to quit.");
    if (opts.noRun) { console.log(`(--no-run: g800's settings and memory are in ${rel(runDir)})`); return; }
    process.exitCode = await g800.launch(exe, runDir);
}

export async function cmdDeploy(args, opts) {
    const ctx = context();
    const r = cmdBuild(args.slice(0, 1), opts, []);
    const port = opts.port || ctx.p?.cfg.serial?.port;
    const baud = +(opts.baud || ctx.p?.cfg.serial?.baud || 1200);
    const flow = opts.noflow ? false : ctx.p?.cfg.serial?.flow !== false;
    const g = r.org.toString(16).toUpperCase();
    console.log(`
On the PC-G850V(S):
  1. Type MON (RETURN), then USER${hex4(r.userEnd)} (RETURN): this reserves the memory.
  2. Load the program, either way:
     a. serial cable: type R (RETURN) on the machine, then run
          pocket deploy ${args[0] || ""} --port PORT${baud !== 1200 ? " --baud " + baud : ""}
        (the machine's TEXT > SIO settings: ${baud} baud, 8 bits, no parity, 1 stop bit, flow ${flow ? "RS/CS" : "none"})
     b. by hand: type S${g} (RETURN), then the bytes of ${rel(r.base)}.txt; check each block with D.
  3. Start it: G${g} (RETURN) in the monitor, or CALL &H${g} from BASIC.`);
    if (!port) { console.log("\n(No port given: nothing was sent. pocket ports lists the serial ports.)"); return; }
    const data = fs.readFileSync(r.base + ".hex");
    console.log(`\nSending ${rel(r.base)}.hex (${data.length} bytes) to ${port} at ${baud} baud... start R on the machine first.`);
    const tty = process.stdout.isTTY;
    await serial.send(port, data, { baud, flow, progress: (s, n) => { if (tty) process.stdout.write(`\r${s}/${n} bytes`); } });
    console.log(`${tty ? "\n" : ""}Sent ${data.length} bytes. The machine shows the address range it loaded, then the * prompt.`);
}

export async function cmdPorts() {
    const ports = await serial.listPorts();
    if (ports === null) fail("the serialport module is not installed (reinstall @pocketkit/cli, or npm install -g serialport)");
    if (!ports.length) { console.log("no serial ports found"); return; }
    for (const p of ports) console.log(`${p.path}${p.manufacturer ? "  " + p.manufacturer : ""}${p.serialNumber ? "  " + p.serialNumber : ""}`);
}

export async function cmdWatch(args, opts, extra) {
    const ctx = context();
    const dirs = ["src", "examples", "inc"].map((d) => path.join(ctx.root, d)).filter(exists);
    const stamp = () => {
        const m = new Map();
        for (const d of dirs) for (const f of walk(d)) m.set(path.join(d, f), fs.statSync(path.join(d, f)).mtimeMs);
        return m;
    };
    const run = (files) => {
        console.log(`\n--- ${new Date().toLocaleTimeString()}`);
        try { cmdTest(files.length ? files.map((f) => rel(f)) : args, opts, extra); } catch (e) { console.log(e.message); }
    };
    let last = stamp();
    run([]);
    console.log("watching src/, examples/ and inc/ (Ctrl-C to stop)");
    setInterval(() => {
        const now = stamp();
        const changed = [...now].filter(([f, t]) => last.get(f) !== t).map(([f]) => f).filter((f) => /\.(fs|asm)$/i.test(f) && !f.includes(`${path.sep}inc${path.sep}`));
        const incChanged = [...now].some(([f, t]) => last.get(f) !== t && f.includes(`${path.sep}inc${path.sep}`));
        last = now;
        if (incChanged) run([]);
        else if (changed.length) run(args.length ? [] : changed);
    }, 500);
    await new Promise(() => {});
}
