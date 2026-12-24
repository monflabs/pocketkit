// Driving rt850, the headless PC-G850VS emulator that runs the real ROM (commands: one per line on
// stdin, numbers in hex; see Sharp-PC-G850VS/tools/rt850/README.md), and the RAM snapshots.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { spawnSync } from "node:child_process";
import { sha1, exists, mkdirp, fail, hex4, mtime } from "../../core/util.mjs";
import { home } from "../../core/home.mjs";
import { tool } from "../../core/tools.mjs";
import { romDir, romOk } from "./rom.mjs";

/** The folder of this rt850's snapshots: they depend on the emulator, so they are kept per binary. */
export function snapDir() {
    const rt = tool("rt850");
    return home("g850", "snapshots", sha1(fs.readFileSync(rt)).slice(0, 12));
}

/**
 * Run rt850 commands; returns stdout. rt850 reads file names with %s (no spaces), so it runs in
 * the snapshot folder; file() names other files.
 */
export function rt850(cmds, cwd = snapDir()) {
    mkdirp(cwd);
    const r = spawnSync(tool("rt850"), [romDir()], { input: cmds.join("\n") + "\n", cwd, encoding: "latin1", maxBuffer: 64 << 20 });
    if (r.error) fail(`rt850 did not run: ${r.error.message}`);
    if (!r.stdout.trim() && (r.stderr || "").trim()) fail(`rt850: ${r.stderr.trim()}`);
    return r.stdout;
}

/** A name rt850 can read from cwd, without spaces: absolute, else relative, else a copy in cwd. */
export function file(p, cwd) {
    const abs = path.resolve(cwd, p);
    if (!/\s/.test(abs)) return abs.split(path.sep).join("/");
    // relative between real paths: rt850 resolves ".." from its real folder (macOS: /var is /private/var)
    const r = fs.existsSync(abs) ? path.relative(fs.realpathSync(cwd), fs.realpathSync(abs)) : "";
    if (r && !/\s/.test(r)) return r.split(path.sep).join("/");
    const copy = path.join(cwd, "tmp-" + path.basename(p).replace(/\s/g, "_"));
    fs.copyFileSync(p, copy);
    return path.basename(copy);
}

/**
 * booted.ram: cold boot, MEMORY CLEAR answered Y; user.ram: the same with MON USER1FFF done
 * (0100h-1FFFh reserved), as Sharp-PC-G850VS/tools/rt850/mkboot.sh makes them.
 */
export function ensureSnapshots() {
    if (!romOk()) fail(`the ROM image is missing: run "pocket setup"`);
    const dir = snapDir();
    const booted = path.join(dir, "booted.ram"), user = path.join(dir, "user.ram");
    if (exists(booted) && exists(user)) return dir;
    rt850(["boot 4000000", "screen", "key 07", "save booted.ram"], dir);
    rt850(["load booted.ram", "bank 3", "reg hl 2000", "reg de 0100", "call EFDC", "bank 1", "reg a 20",
           "reg bc 9000", "reg de 0000", "call BFEE", "save user.ram"], dir);
    if (!exists(booted) || !exists(user)) fail("rt850 did not save the snapshots");
    return dir;
}

/**
 * userXXXX.ram: booted, then MON USERXXXX (the ROM's USER command, 03:EFDC), and the screen cleared
 * as in user.ram. Made again when older than booted.ram or this file.
 */
export function userSnapshot(end) {
    const dir = ensureSnapshots();
    if (end === 0x1fff) return path.join(dir, "user.ram");      // what the kit's tests use (mkboot.sh)
    const name = `user${hex4(end).toLowerCase()}.ram`;
    const snap = path.join(dir, name);
    if (!exists(snap) || mtime(snap) < Math.max(mtime(path.join(dir, "booted.ram")), mtime(fileURLToPath(import.meta.url))))
        rt850(["load booted.ram", "bank 3", `reg hl ${hex4(end + 1)}`, "reg de 0100", "call EFDC", "bank 1",
               "reg a 20", "reg bc 9000", "reg de 0000", "call BFEE", `save ${name}`], dir);
    if (!exists(snap)) fail(`rt850 could not make ${name} (USER${hex4(end)})`);
    return snap;
}

/** The LCD rows of an rt850 "lcd" dump. */
export function lcdRows(out) {
    return [...out.matchAll(/^L\d:(\w+)/gm)].map((m) => Buffer.from(m[1].slice(0, 288), "hex"));
}

/** The memory lines "ADDR: XX XX ..." of an rt850 output. */
export function dumps(out) {
    const mem = {};
    for (const m of out.matchAll(/^([0-9A-F]{4}): ([0-9A-F ]+)$/gm)) mem[parseInt(m[1], 16)] = Buffer.from(m[2].replace(/ /g, ""), "hex");
    return mem;
}
