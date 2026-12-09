// Write npm/<platform>/package.json and README.md for the four per-OS packages, at the main
// package's version, and list them in the main package's optionalDependencies (npm installs only
// the one whose os, cpu and libc match). Their bin/ and LICENSES/ come from scripts/build_native.py.
// In the repository, it also gives pkforth the same version (pkforth/src/version.h).
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const PKG = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const main = JSON.parse(fs.readFileSync(path.join(PKG, "package.json"), "utf8"));
export const PLATFORMS = {
    "darwin-universal": { os: ["darwin"], cpu: ["arm64", "x64"], what: "macOS 11 or later, Apple Silicon and Intel" },
    // libc: z88dk-z80asm and g800 are linked with glibc, so npm skips these on musl (Alpine)
    "linux-x64": { os: ["linux"], cpu: ["x64"], libc: ["glibc"], what: "Linux on x86-64 (glibc)" },
    "linux-arm64": { os: ["linux"], cpu: ["arm64"], libc: ["glibc"], what: "Linux on ARM64 (glibc)" },
    "win32-x64": { os: ["win32"], cpu: ["x64"], what: "Windows on x64" },
};

for (const [name, p] of Object.entries(PLATFORMS)) {
    const dir = path.join(PKG, "npm", name);
    fs.mkdirSync(dir, { recursive: true });
    const pj = {
        name: `@pocketkit/${name}`, version: main.version,
        description: `The native tools of @pocketkit/cli for ${p.what}: pkforth, z88dk-z80asm, rt850, g800`,
        os: p.os, cpu: p.cpu, ...(p.libc && { libc: p.libc }), files: ["bin", "LICENSES"], license: "SEE LICENSE IN LICENSES",
        repository: main.repository, publishConfig: { access: "public" },
    };
    fs.writeFileSync(path.join(dir, "package.json"), JSON.stringify(pj, null, 2) + "\n");
    fs.writeFileSync(path.join(dir, "README.md"),
        `# @pocketkit/${name}\n\nThe native programs of [@pocketkit/cli](https://www.npmjs.com/package/@pocketkit/cli) for ${p.what}. ` +
        `Installed with @pocketkit/cli; not meant to be used alone.\n\n` +
        `- \`pkforth\`: the Forth-to-Z80 compiler (MIT, with Forth850's BSD-3-Clause code)\n` +
        `- \`z88dk-z80asm\`: z88dk's Z80 assembler, v2.5 (Artistic License 2.0)\n` +
        `- \`rt850\`: the headless PC-G850VS emulator (MIT, with g800's Z80 core, BSD-2-Clause)\n` +
        `- \`g800\`: maruhiro's PC-G850 emulator (BSD-2-Clause), with SDL2 linked in (zlib)\n\n` +
        `The licences are in LICENSES/.\n`);
}
main.optionalDependencies = {
    ...Object.fromEntries(Object.keys(PLATFORMS).map((n) => [`@pocketkit/${n}`, main.version])),
    serialport: main.optionalDependencies?.serialport || "^12.0.0",
};
fs.writeFileSync(path.join(PKG, "package.json"), JSON.stringify(main, null, 2) + "\n");
// pkforth has the CLI's version: write it into its source when the repository is here
const versionH = path.join(PKG, "..", "pkforth", "src", "version.h");
if (fs.existsSync(versionH)) {
    const h = fs.readFileSync(versionH, "utf8");
    const nh = h.replace(/#define PKFORTH_VERSION "[^"]*"/, `#define PKFORTH_VERSION "${main.version}"`);
    if (nh !== h) { fs.writeFileSync(versionH, nh); console.log(`pkforth/src/version.h: ${main.version} (rebuild pkforth)`); }
}
console.log(`platforms: ${Object.keys(PLATFORMS).length} packages at ${main.version}`);
