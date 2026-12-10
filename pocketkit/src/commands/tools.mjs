// Commands about the tools and the machine: setup, doctor, keys, ref, clean, pkforth. What depends
// on the machine comes from the project's target (pocket.json), or --target outside a project.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { VERSION, PKG, fail, exists, rel, walk, sha1 } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import * as manifest from "../core/manifest.mjs";
import { TOOLS, findTool, platformPackage, g800Config, tool } from "../core/tools.mjs";
import { home } from "../core/home.mjs";
import { listPorts } from "../core/serial.mjs";
import { targetFor } from "../targets/index.mjs";

export async function cmdSetup(args, opts = {}) {
    await targetFor(project.maybeLoad(), opts).setup(opts);
}

export async function cmdDoctor(args, opts = {}) {
    let bad = 0;
    const line = (ok, what, detail = "") => { console.log(`${ok ? "ok  " : "--  "} ${what}${detail ? ": " + detail : ""}`); if (!ok) bad++; };
    const major = +process.versions.node.split(".")[0];
    line(major >= 18, `Node ${process.versions.node}`, major >= 18 ? "" : "pocket needs Node 18 or later");
    console.log(`     @pocketkit/cli ${VERSION} in ${PKG}; tools package for this system: ${platformPackage() || "none"}`);
    const p = project.maybeLoad();
    const tg = targetFor(p, opts);
    console.log(`     target ${tg.name} (${tg.title})${p ? ", from pocket.json" : opts.target ? "" : ", the default: --target picks another"}`);
    for (const name of tg.tools) {
        const t = findTool(name);
        let ver = "";
        if (t && name === "pkforth") ver = (spawnSync(t.path, ["--version"], { encoding: "utf8" }).stdout || "").trim();
        if (t && name === "z80asm") ver = ((spawnSync(t.path, [], { encoding: "utf8" }).stdout || "").split("\n")[0] || "").trim();
        if (t && name === "pkforth" && ver && ver !== `pkforth ${VERSION}`) { line(false, `${name} (${t.source})`, `${t.path}  [${ver}], but this pocket is ${VERSION}`); continue; }
        if (t && name === "g800" && !g800Config(t.path)) { line(false, `${name} (${t.source})`, `${t.path}, but g800config.en is not next to it`); continue; }
        line(!!t, `${name}${t ? " (" + t.source + ")" : ""}`, t ? `${t.path}${ver ? "  [" + ver + "]" : ""}` : `not found: ${TOOLS[name].what}`);
    }
    for (const c of tg.checks()) line(c.ok, c.what, c.detail);
    let ports, why = "";
    try { ports = await listPorts(); } catch (e) { ports = undefined; why = e.message; }
    line(!!ports, "serial module (deploy --port)", ports === null ? "serialport is not installed: deploy prints the manual steps only" : ports ? `${ports.length} port(s)` : why);
    if (p) {
        const m = manifest.read(p.root);
        const changed = Object.entries(m.files).filter(([f, h]) => !f.startsWith(".pocket/") && exists(p.file(f)) && sha1(fs.readFileSync(p.file(f))) !== h).map(([f]) => f);
        const missing = Object.keys(m.files).filter((f) => !exists(p.file(f)));
        line(!missing.length, `project ${rel(p.root)} (target ${p.cfg.target}, made with pocketkit ${p.cfg.pocketkit})`,
             missing.length ? `${missing.length} installed files missing (pocket refresh)` : changed.length ? `you changed: ${changed.join(", ")}` : "");
        line(exists(p.file(p.cfg.main)), `main ${p.cfg.main}`);
    }
    if (bad) process.exitCode = 1;
}

export function cmdKeys(args, opts = {}) {
    if (!args.length) fail('usage: pocket keys "TEXT"   (then add 28 for RETURN)');
    console.log(targetFor(project.maybeLoad(), opts).keys(args.join(" ")));
}

/** Where a ROM routine, RAM variable or constant is defined, and where the guide talks about it. */
export function cmdRef(args, opts) {
    const q = args[0];
    if (!q) fail("usage: pocket ref NAME|ADDRESS   e.g. pocket ref PUTSTR, pocket ref BFF1");
    const p = project.maybeLoad();
    const t = targetFor(p, opts);
    const incDir = t.incDirs(p)[0];
    // a query that reads as a 16-bit hex number (BFF1, 0BFF1h, 0x7F10) is also looked up as an address
    const hx = /^(?:0x)?0?([0-9a-f]{1,4})h?$/i.exec(q);
    const addr = hx ? parseInt(hx[1], 16) : null;
    const hits = [];
    for (const f of fs.readdirSync(incDir).filter((x) => x.endsWith(".inc"))) {
        fs.readFileSync(path.join(incDir, f), "utf8").split("\n").forEach((l, i) => {
            const m = /^\s*(\w+)\s+equ\s+(\w+)/i.exec(l) || /^\s*MACRO\s+(\w+)/i.exec(l);
            if (!m) return;
            const okName = m[1].toUpperCase().includes(q.toUpperCase());
            const okAddr = addr !== null && /^[0-9][0-9a-f]*h$/i.test(m[2] || "") && parseInt(m[2], 16) === addr;
            if (okName || okAddr) hits.push({ name: m[1], line: `inc/${f}:${i + 1}: ${l.trim().slice(0, 150)}` });
        });
    }
    if (!hits.length) { console.log(`no name or address ${q} in inc/`); return; }
    const exact = hits.filter((h) => h.name.toUpperCase() === q.toUpperCase() || (addr !== null && /equ\s+0*([0-9A-F]+)h/i.test(h.line) && parseInt(/equ\s+0*([0-9A-F]+)h/i.exec(h.line)[1], 16) === addr));
    const shown = (exact.length ? exact : hits).slice(0, opts.all ? 999 : 12);
    for (const h of shown) console.log(h.line);
    if (!exact.length && hits.length > shown.length) console.log(`(${hits.length - shown.length} more: --all)`);
    const names = [...new Set(shown.map((h) => h.name))].slice(0, 3);
    const docs = t.docsDir;
    const local = p && exists(p.file(t.projectDocs)) ? t.projectDocs : rel(docs);
    for (const nm of names) {
        const re = new RegExp(`^#+ .*\\b${nm}\\b|^\\| *(\\w+ +)?\\b${nm}\\b`, "m");
        const found = [];
        for (const f of walk(docs)) {
            const lines = fs.readFileSync(path.join(docs, f), "utf8").split("\n");
            lines.forEach((l, i) => { if (re.test(l) && found.length < 6) found.push(`${local}/${f}:${i + 1}: ${l.trim().slice(0, 110)}`); });
        }
        if (found.length) { console.log(`\n${nm} in the guide:`); for (const x of found) console.log("  " + x); }
    }
}

export function cmdClean() {
    const p = project.load();
    fs.rmSync(p.file("build"), { recursive: true, force: true });
    console.log("removed build/");
}

/** pkforth itself, with the target's --target and (in a project) pocket.json's "pkforth" options first:
 *  the options given here come after them, so they win (a later --target replaces the target's). */
export function cmdPkforth(args) {
    const p = project.maybeLoad();
    const t = targetFor(p);
    if (!t.pkforthTarget) fail(`the ${t.name} target does not use pkforth`);
    const r = spawnSync(tool("pkforth"), ["--target", t.pkforthTarget, ...(p?.cfg.pkforth || []), ...args], { stdio: "inherit" });
    process.exitCode = r.status ?? 1;
}

export function cmdHome() { console.log(home()); }
