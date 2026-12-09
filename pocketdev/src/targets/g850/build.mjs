// Building a program: a .fs file is compiled by pkforth (--target g850), then the assembly is
// assembled by z88dk-z80asm. Ported from Sharp-PC-G850VS/tools/g850build.py: same files, same bytes.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { tool } from "../../core/tools.mjs";
import { fail, mkdirp, parseNum, hex4 } from "../../core/util.mjs";
import { ihex, typein } from "../../core/ihex.mjs";
import { parseForth } from "./directives.mjs";

export const STACKS = { "--dstack": 256, "--rstack": 128, "--bstack": 16 };   // pkforth's defaults (bstack in numbers)
export const LIMIT = 0x7700;            // the system work area starts here

/** Bytes pkforth puts at the end of the USER area: the stacks, 8 bytes a B-stack number, a spare cell. */
export function stackBytes(opts) {
    const size = { ...STACKS };
    for (let i = 0; i < opts.length - 1; i++) if (opts[i] in size) size[opts[i]] = parseNum(opts[i + 1]);
    return size["--dstack"] + size["--rstack"] + 8 * size["--bstack"] + 2;
}

export function isForth(src) { return /\.(fs|fth|4th|f)$/i.test(src); }

/** pkforth options: the project's, then the source's "\ pkforth" lines, then the command line's. */
export function forthOptions(project, src, extra = []) {
    const spec = parseForth(fs.readFileSync(src, "utf8"));
    return [...(project?.cfg.pkforth || []), ...spec.pkforth, ...extra];
}

export function compileForth(src, opts, outAsm, cwd) {
    mkdirp(path.dirname(outAsm));
    const r = spawnSync(tool("pkforth"), ["--target", "g850", ...opts, src, "-o", outAsm], { cwd, encoding: "utf8" });
    if (r.error) fail(`pkforth did not run: ${r.error.message}`);
    return { ok: r.status === 0, status: r.status, stderr: (r.stderr || "") + (r.stdout || "") };
}

/** Assemble src into outBin (z80asm -b); the object file goes in outDir/obj. Throws on errors. */
export function assemble(src, outBin, incDirs) {
    const outDir = path.dirname(outBin);
    mkdirp(outDir);
    // z80asm puts -o under -O as well, so both are given relative to the source's folder
    const cwd = path.dirname(src);
    const args = ["-b", ...incDirs.map((d) => "-I" + d), "-O" + path.relative(cwd, path.join(outDir, "obj")),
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
    const data = assemble(asm, base + ".bin", incDirs);
    const end = org + data.length - 1;
    if (end >= LIMIT) fail(`${name} ends at ${hex4(end)}h: beyond the RAM a program can use (${hex4(LIMIT - 1)}h)`);
    fs.writeFileSync(base + ".hex", ihex(data, org));
    fs.writeFileSync(base + ".txt", typein(data, org));
    const stacks = forth ? stackBytes(opts) : 0;
    const userEnd = forth ? (end + stacks) | 0xff : Math.max(end | 0xff, 0x1ff);
    return { name, base, forth, data, org, end, stacks, userEnd, opts };
}
