// Commands about the tools and the machine: setup, doctor, keys, ref, clean, pkforth.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { VERSION, PKG, fail, exists, rel, walk, sha1 } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import * as manifest from "../core/manifest.mjs";
import { TOOLS, findTool, platformPackage, g800Config, tool } from "../core/tools.mjs";
import { home } from "../core/home.mjs";
import { ensureRom, romDir, romOk } from "../targets/g850/rom.mjs";
import { ensureSnapshots, snapDir } from "../targets/g850/rt850.mjs";
import { keys } from "../targets/g850/keys.mjs";
import { KIT, RES } from "../targets/g850/index.mjs";
import { listPorts } from "../targets/g850/serial.mjs";

export async function cmdSetup() {
    console.log(`ROM image: ${await ensureRom()} (${romDir()})`);
    console.log(`snapshots: ${ensureSnapshots()}`);
    console.log("ready: pocket test runs programs on the real ROM.");
}

export async function cmdDoctor() {
    let bad = 0;
    const line = (ok, what, detail = "") => { console.log(`${ok ? "ok  " : "--  "} ${what}${detail ? ": " + detail : ""}`); if (!ok) bad++; };
    const major = +process.versions.node.split(".")[0];
    line(major >= 18, `Node ${process.versions.node}`, major >= 18 ? "" : "pocket needs Node 18 or later");
    console.log(`     @pocketkit/cli ${VERSION} in ${PKG}; tools package for this system: ${platformPackage() || "none"}`);
    for (const name of Object.keys(TOOLS)) {
        const t = findTool(name);
        let ver = "";
        if (t && name === "pkforth") ver = (spawnSync(t.path, ["--version"], { encoding: "utf8" }).stdout || "").trim();
        if (t && name === "z80asm") ver = ((spawnSync(t.path, [], { encoding: "utf8" }).stdout || "").split("\n")[0] || "").trim();
        if (t && name === "pkforth" && ver && ver !== `pkforth ${VERSION}`) { line(false, `${name} (${t.source})`, `${t.path}  [${ver}], but this pocket is ${VERSION}`); continue; }
        if (t && name === "g800" && !g800Config(t.path)) { line(false, `${name} (${t.source})`, `${t.path}, but g800config.en is not next to it`); continue; }
        line(!!t, `${name}${t ? " (" + t.source + ")" : ""}`, t ? `${t.path}${ver ? "  [" + ver + "]" : ""}` : `not found: ${TOOLS[name].what}`);
    }
    line(romOk(), "ROM image", romOk() ? romDir() : `missing: pocket setup`);
    let snaps = false;
    try { snaps = exists(path.join(snapDir(), "user.ram")); } catch { /* rt850 missing */ }
    line(snaps, "RAM snapshots", snaps ? snapDir() : "missing: pocket setup");
    const ports = await listPorts();
    line(ports !== null, "serial module (deploy --port)", ports === null ? "serialport is not installed: deploy prints the manual steps only" : `${ports.length} port(s)`);
    const p = project.maybeLoad();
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

export function cmdKeys(args) {
    if (!args.length) fail('usage: pocket keys "TEXT"   (then add 28 for RETURN)');
    console.log(keys(args.join(" ")));
}

/** Where a ROM routine, RAM variable or constant is defined, and where the guide talks about it. */
export function cmdRef(args, opts) {
    const q = args[0];
    if (!q) fail("usage: pocket ref NAME|ADDRESS   e.g. pocket ref PUTSTR, pocket ref BFF1");
    const p = project.maybeLoad();
    const incDir = p && exists(p.file("inc")) ? p.file("inc") : path.join(KIT, "inc");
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
    const docs = path.join(RES, "Sharp-PC-G850VS", "docs");
    const local = p && exists(p.file(".pocket", "Sharp-PC-G850VS", "docs")) ? ".pocket/Sharp-PC-G850VS/docs" : rel(docs);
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

export function cmdPkforth(args) {
    const r = spawnSync(tool("pkforth"), args, { stdio: "inherit" });
    process.exitCode = r.status ?? 1;
}

export function cmdHome() { console.log(home()); }
