// Finds the native programs: pkforth, z80asm, rt850 and g800.
// Order: the POCKET_<TOOL> environment variable; when pocketkit runs from the pocketkit
// repository, the tools built there; the per-OS package @pocketkit/<platform>; the PATH.
// In the repository, the tools built from its sources come before the package, which
// npm install puts in node_modules at the last published version.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { createRequire } from "node:module";
import { PKG, EXE, exists, fail } from "./util.mjs";

const require = createRequire(import.meta.url);

export const TOOLS = {
    pkforth: { file: "pkforth", env: "POCKET_PKFORTH", what: "the pkforth compiler" },
    z80asm: { file: "z88dk-z80asm", env: "POCKET_Z80ASM", what: "the z88dk-z80asm assembler" },
    rt850: { file: "rt850", env: "POCKET_RT850", what: "rt850, the headless PC-G850VS emulator" },
    g800: { file: "g800", env: "POCKET_G800", what: "g800, the PC-G850VS emulator with a window" },
};

/** Linux with musl (Alpine) rather than glibc: the Linux packages are for glibc only. */
function musl() {
    if (process.platform !== "linux") return false;
    try { return !process.report.getReport().header.glibcVersionRuntime; } catch { return false; }
}

/** The npm package that holds this system's binaries. */
export function platformPackage() {
    const p = process.platform, a = process.arch;
    if (p === "darwin") return "@pocketkit/darwin-universal";
    if (p === "linux" && (a === "x64" || a === "arm64") && !musl()) return `@pocketkit/linux-${a}`;
    if (p === "win32" && a === "x64") return "@pocketkit/win32-x64";
    return null;
}

function packageBin() {
    const name = platformPackage();
    if (!name) return null;
    try { return path.join(path.dirname(require.resolve(`${name}/package.json`)), "bin"); }
    catch { return null; }
}

/** When pocketkit runs from the repository (pocketkit/ next to pkforth/ and Sharp-PC-G850VS/). */
export const REPO = (() => {
    const r = path.dirname(PKG);
    return exists(path.join(r, "pkforth", "src")) && exists(path.join(r, "Sharp-PC-G850VS", "tools")) ? r : null;
})();

function repoCandidates(tool) {
    if (!REPO) return [];
    const home = os.homedir();
    const pkg = platformPackage();
    const built = pkg ? [path.join(PKG, "npm", pkg.split("/")[1], "bin", TOOLS[tool].file + EXE)] : [];   // scripts/build_native.py
    const z88 = process.env.Z88DK || path.join(home, "tools", "z88dk");
    return built.concat({
        pkforth: [path.join(REPO, "pkforth", "pkforth" + EXE)],
        rt850: [path.join(REPO, "Sharp-PC-G850VS", "tools", "rt850", "rt850" + EXE)],
        z80asm: [path.join(z88, "bin", "z88dk-z80asm" + EXE)],
        g800: [process.env.G800_EXE, path.join(home, "tools", "g800", "g800", "g800" + EXE)].filter(Boolean),
    }[tool]);
}

function onPath(file) {
    for (const dir of (process.env.PATH || "").split(path.delimiter)) {
        const p = path.join(dir, file + EXE);
        if (dir && exists(p)) return p;
    }
    return null;
}

/** { path, source } for a tool, or null. */
export function findTool(tool) {
    const t = TOOLS[tool];
    const env = process.env[t.env];
    if (env) return exists(env) ? { path: env, source: `$${t.env}` } : null;
    for (const p of repoCandidates(tool)) if (exists(p)) return { path: p, source: "repository" };
    const pb = packageBin();
    if (pb && exists(path.join(pb, t.file + EXE))) return { path: path.join(pb, t.file + EXE), source: platformPackage() };
    const p = onPath(t.file);
    return p ? { path: p, source: "PATH" } : null;
}

export function tool(name) {
    const t = findTool(name);
    if (t) return t.path;
    const pkg = platformPackage();
    fail(`${TOOLS[name].what} was not found. ` +
         (pkg ? `It comes with the package ${pkg}, installed with @pocketkit/cli: reinstall it (npm install -g @pocketkit/cli), `
              : `@pocketkit/cli has no prebuilt tools for ${process.platform}-${process.arch}${musl() ? " with musl (its Linux tools need glibc)" : ""}: `) +
         `or set ${TOOLS[name].env} to its path. (pocket doctor checks every tool.)`);
}

/** g800's English settings file, next to its binary. */
export function g800Config(g800) {
    const p = path.join(path.dirname(g800), "g800config.en");
    return fs.existsSync(p) ? p : null;
}
