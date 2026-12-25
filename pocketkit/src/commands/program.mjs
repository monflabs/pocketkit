// Commands on a program: build, test, run, deploy, ports, watch. They are the same for every
// target: what depends on the machine is in the project's target (pocket.json), see targets/index.mjs.
import fs from "node:fs";
import path from "node:path";
import { fail, exists, isFile, rel, walk } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import * as serial from "../core/serial.mjs";
import { targetFor } from "../targets/index.mjs";

/** The project (or none), its target, and where output goes. */
function context(opts = {}) {
    const p = project.maybeLoad();
    const root = p ? p.root : process.cwd();
    return { p, t: targetFor(p, opts), root, buildDir: path.join(root, "build") };
}

/** A source named on the command line: a path, or NAME in src/ or examples/; else the project's main. */
function source(ctx, arg) {
    if (!arg) {
        if (!ctx.p) fail("give a .fs, .asm or .bas file (or run inside a project, where pocket.json names the main one)");
        return ctx.p.file(ctx.p.cfg.main);
    }
    if (isFile(arg)) return path.resolve(arg);
    // a path without its extension (examples/mandel), from here or from the project's folder
    for (const base of [path.resolve(arg), path.join(ctx.root, arg)])
        for (const ext of [".fs", ".asm", ".bas"]) if (isFile(base + ext)) return base + ext;
    const found = [];
    for (const dir of ["src", "examples"]) {
        const f = ["", ".fs", ".asm", ".bas"].map((ext) => path.join(ctx.root, dir, arg + ext)).find(isFile);
        if (f) found.push(f);
    }
    // the same name in src/ and examples/ (pocket add NAME of an example's name): say which one
    if (found.length > 1)
        fail(`${arg} is in both src/ and examples/: give ${found.map((f) => rel(f).split(path.sep).join("/").replace(/\.(fs|asm|bas)$/, "")).join(" or ")}`);
    if (found.length) return found[0];
    fail(`no file ${arg}`);
}

export function cmdBuild(args, opts, extra) {
    const ctx = context(opts);
    const r = ctx.t.build(source(ctx, args[0]), { project: ctx.p, org: opts.org, extra, outDir: ctx.buildDir });
    for (const l of r.lines) console.log(l);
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
            if (!/\.(fs|asm|bas)$/i.test(f)) continue;
            const text = fs.readFileSync(path.join(d, f), "utf8");
            if (/^\s*[;']\s*@(expect|keys|type)\b|^\s*\\\s+(expect|error|setup)\b/m.test(text)) out.add(path.join(d, f));
        }
    }
    return [...out].filter(isFile);
}

export function cmdTest(args, opts, extra) {
    const ctx = context(opts);
    const files = args.length ? args.map((a) => source(ctx, a)) : testSources(ctx);
    if (!files.length) fail("nothing to test: give a file, or put test lines in the sources");
    const cols = ctx.t.screenCols;
    let bad = 0, skipped = 0;
    for (const f of files) {
        let res;
        try { res = ctx.t.test(f, { project: ctx.p, user: opts.user, extra, outDir: path.join(ctx.buildDir, "test") }); }
        catch (e) { res = { fails: [e.message], screen: [] }; }
        if (res.skipped) { skipped++; console.log("skip  " + rel(f)); continue; }
        console.log((res.fails.length ? "FAIL  " : "ok    ") + rel(f));
        for (const x of res.fails) console.log("      " + x.replace(/\n/g, "\n      "));
        if (opts.verbose && res.screen.length) {
            console.log("  +" + "-".repeat(cols) + "+");
            for (const s of res.screen) console.log("  |" + s + "|");
            console.log("  +" + "-".repeat(cols) + "+");
            if (res.regsLine) console.log("  " + res.regsLine);
            if (res.size !== undefined) console.log(`  ${res.size} bytes${res.states ? `, ${res.states} T-states (${(res.states / 8e6).toFixed(3)} s at 8 MHz)` : ""}`);
        }
        if (opts.art && res.lcd?.length) console.log(ctx.t.art(res.lcd));
        bad += res.fails.length ? 1 : 0;
    }
    console.log(`${files.length - skipped - bad}/${files.length - skipped} passed on ${ctx.t.tester}${skipped ? `, ${skipped} skipped` : ""}`);
    if (bad) process.exitCode = 1;
}

export async function cmdRun(args, opts) {
    const ctx = context(opts);
    process.exitCode = await ctx.t.run(source(ctx, args[0]), { project: ctx.p, user: opts.user, noRun: opts.noRun, buildDir: ctx.buildDir });
}

export async function cmdDeploy(args, opts) {
    const ctx = context(opts);
    const r = cmdBuild(args.slice(0, 1), opts, []);
    const port = opts.port || ctx.p?.cfg.serial?.port;
    const baud = +(opts.baud || ctx.p?.cfg.serial?.baud || 1200);
    const flow = opts.noflow ? false : ctx.p?.cfg.serial?.flow !== false;
    const d = ctx.t.deploy(r, { arg: args[0] || "", baud, flow });
    console.log(d.steps);
    if (!port) { console.log("\n(No port given: nothing was sent. pocket ports lists the serial ports.)"); return; }
    const data = Buffer.concat([fs.readFileSync(d.file), d.after || Buffer.alloc(0)]);
    console.log(`\nSending ${rel(d.file)} (${data.length} bytes) to ${port} at ${baud} baud... ${d.sending}`);
    const tty = process.stdout.isTTY;
    await serial.send(port, data, { baud, flow, linePause: d.linePause || 0, progress: (s, n) => { if (tty) process.stdout.write(`\r${s}/${n} bytes`); } });
    console.log(`${tty ? "\n" : ""}Sent ${data.length} bytes. ${d.sent}`);
}

/** pocket receive FILE: a BASIC program sent by the machine (TEXT > Sio > Save), as a source. */
export async function cmdReceive(args, opts) {
    const ctx = context(opts);
    if (args.length !== 1) fail("usage: pocket receive FILE.bas [--port P] [--baud N] [--noflow] [--force]");
    if (!ctx.t.receive) fail(`the ${ctx.t.title} has no receive`);
    const out = path.resolve(args[0]);
    if (!/\.bas$/i.test(out)) fail("the file to write is a BASIC source: FILE.bas");
    if (exists(out) && !opts.force) fail(`${rel(out)} exists: --force replaces it`);
    const port = opts.port || ctx.p?.cfg.serial?.port;
    const baud = +(opts.baud || ctx.p?.cfg.serial?.baud || 1200);
    const flow = opts.noflow ? false : ctx.p?.cfg.serial?.flow !== false;
    const r = ctx.t.receive({ baud, flow });
    console.log(r.steps);
    if (!port) { console.log("\n(No port given: nothing was received. pocket ports lists the serial ports.)"); return; }
    const tty = process.stdout.isTTY;
    const data = await serial.receive(port, {
        baud, flow,
        waiting: () => console.log(`\nWaiting on ${port} at ${baud} baud: start Save on the machine (Ctrl-C stops).`),
        progress: (n) => { if (tty) process.stdout.write(`\r${n} bytes`); },
    });
    if (tty && data.length) process.stdout.write("\n");
    if (!data.length) fail("nothing was received");
    const text = r.source(data);
    const lines = text.split("\n").filter(Boolean).length;
    fs.writeFileSync(out, text);
    console.log(`Received ${data.length} bytes${data.includes(0x1a) ? "" : " (no end-of-file byte: the transfer may be incomplete)"}: ${lines} lines, written to ${rel(out)}.`);
}

export async function cmdPorts() {
    const ports = await serial.listPorts();
    if (ports === null) fail("the serialport module is not installed (reinstall @pocketkit/cli, or npm install -g serialport)");
    if (!ports.length) { console.log("no serial ports found"); return; }
    // macOS: open the call-out device (/dev/cu.*); /dev/tty.* waits for a carrier the machine never gives
    const name = (x) => (process.platform === "darwin" ? x.replace(/^\/dev\/tty\./, "/dev/cu.") : x);
    for (const p of ports) console.log(`${name(p.path)}${p.manufacturer ? "  " + p.manufacturer : ""}${p.serialNumber ? "  " + p.serialNumber : ""}`);
}

export async function cmdWatch(args, opts, extra) {
    const ctx = context(opts);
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
        const changed = [...now].filter(([f, t]) => last.get(f) !== t).map(([f]) => f).filter((f) => /\.(fs|asm|bas)$/i.test(f) && !f.includes(`${path.sep}inc${path.sep}`));
        const incChanged = [...now].some(([f, t]) => last.get(f) !== t && f.includes(`${path.sep}inc${path.sep}`));
        last = now;
        if (incChanged) run([]);
        else if (changed.length) run(args.length ? [] : changed);
    }, 500);
    await new Promise(() => {});
}
