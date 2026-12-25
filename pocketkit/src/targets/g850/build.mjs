// Building a program: a .fs file is compiled by pkforth (--target g850), then its assembly is
// assembled by pkforth too; an .asm file is assembled by z88dk-z80asm. Ported from
// Sharp-PC-G850VS/tools/g850build.py: same files, same bytes. The options come from pocket.json:
// "pkforth" (then the source's "\ pkforth" lines and the command line's) and, for .asm sources,
// "z80asm".
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { tool } from "../../core/tools.mjs";
import { fail, mkdirp, parseNum, hex4 } from "../../core/util.mjs";
import { ihex, typein } from "../../core/ihex.mjs";
import { parseForth } from "./directives.mjs";

export const STACKS = { "--dstack": 256, "--rstack": 128, "--fstack": 16 };   // pkforth's defaults (fstack in numbers)
export const LIMIT = 0x7700;            // the system work area starts here
export const PKFORTH_TARGET = "g850";   // pkforth's --target for this machine

/** Bytes pkforth puts at the end of the USER area: the stacks, 8 bytes a number of the float stack
 *  of --float bcd (f32-stack and f64-stack keep theirs in the program), a spare cell. */
export function stackBytes(opts) {
    const size = { ...STACKS };
    let bcd = false;
    for (let i = 0; i < opts.length - 1; i++) {
        if (opts[i] in size) size[opts[i]] = parseNum(opts[i + 1]);
        else if (opts[i] === "--float") bcd = opts[i + 1] === "bcd";
    }
    return size["--dstack"] + size["--rstack"] + (bcd ? 8 * size["--fstack"] : 0) + 2;
}

export function isForth(src) { return /\.(fs|fth|4th|f)$/i.test(src); }

/** pkforth options: the project's, then the source's "\ pkforth" lines, then the command line's. */
export function forthOptions(project, src, extra = []) {
    const spec = parseForth(fs.readFileSync(src, "utf8"));
    const opts = [...(project?.cfg.pkforth || []), ...spec.pkforth, ...extra];
    if (opts.includes("--target"))
        fail(`pkforth's --target comes from the project's target (${PKFORTH_TARGET}): remove it from the options`);
    return opts;
}

/** z80asm options: pocket.json's "z80asm" list (for example "-DDEBUG=1"). */
export function asmOptions(project) { return project?.cfg.z80asm || []; }

export function compileForth(src, opts, outAsm, cwd) {
    mkdirp(path.dirname(outAsm));
    const r = spawnSync(tool("pkforth"), ["--target", PKFORTH_TARGET, ...opts, src, "-o", outAsm], { cwd, encoding: "utf8" });
    if (r.error) fail(`pkforth did not run: ${r.error.message}`);
    return { ok: r.status === 0, status: r.status, stderr: (r.stderr || "") + (r.stdout || "") };
}

/** Assemble pkforth's output asm into outBin, with pkforth's own assembler. Throws on errors. */
export function assembleForth(asm, outBin) {
    mkdirp(path.dirname(outBin));
    const r = spawnSync(tool("pkforth"), ["--target", PKFORTH_TARGET, asm, "-o", outBin], { encoding: "utf8" });
    if (r.error) fail(`pkforth did not run: ${r.error.message}`);
    if (r.status !== 0) fail(`assembly failed:\n${(r.stdout || "") + (r.stderr || "")}`.trim());
    return fs.readFileSync(outBin);
}

/** Assemble src into outBin (z80asm -b); the object file goes in outDir/obj. Throws on errors. */
export function assemble(src, outBin, incDirs, asmOpts = []) {
    const outDir = path.dirname(outBin);
    mkdirp(outDir);
    // z80asm puts -o under -O as well, so both are given relative to the source's folder
    const cwd = path.dirname(src);
    const args = ["-b", ...asmOpts, ...incDirs.map((d) => "-I" + d), "-O" + path.relative(cwd, path.join(outDir, "obj")),
                  "-o" + path.relative(path.join(outDir, "obj"), outBin), path.basename(src)];
    const r = spawnSync(tool("z80asm"), args, { cwd, encoding: "utf8" });
    if (r.error) fail(`z88dk-z80asm did not run: ${r.error.message}`);
    if (r.status !== 0) fail(`assembly failed:\n${(r.stdout || "") + (r.stderr || "")}`.trim());
    return fs.readFileSync(outBin);
}

/**
 * Build src into outDir/NAME.{asm,bin,hex,txt}.
 * opts: { org, extra (pkforth options), incDirs, project }. Returns what g850build.py prints.
 */
export function build(src, { org = 0x100, extra = [], incDirs = [], project = null, outDir }) {
    const name = path.basename(src).replace(/\.[^.]+$/, "");
    const base = path.join(outDir, name);
    const forth = isForth(src);
    let asm = src, opts = [];
    if (forth) {
        opts = forthOptions(project, src, extra);
        if (!opts.includes("--org")) opts.push("--org", hex4(org) + "h");
        const c = compileForth(src, opts, base + ".asm", project ? project.root : path.dirname(src));
        if (!c.ok) fail(c.stderr.trim());
        asm = base + ".asm";
    } else if (extra.length) fail(`unknown option ${extra[0]} (pkforth's options go with a .fs source)`);
    const data = forth ? assembleForth(asm, base + ".bin") : assemble(asm, base + ".bin", incDirs, asmOptions(project));
    const end = org + data.length - 1;
    if (end >= LIMIT) fail(`${name} ends at ${hex4(end)}h: beyond the RAM a program can use (${hex4(LIMIT - 1)}h)`);
    fs.writeFileSync(base + ".hex", ihex(data, org));
    fs.writeFileSync(base + ".txt", typein(data, org));
    const stacks = forth ? stackBytes(opts) : 0;
    const userEnd = forth ? (end + stacks) | 0xff : Math.max(end | 0xff, 0x1ff);
    return { name, base, forth, data, org, end, stacks, userEnd, opts };
}
