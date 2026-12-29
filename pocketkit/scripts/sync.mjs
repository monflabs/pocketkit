// Copy the kit's resources into resources/ (git-ignored): run before tests and before npm pack.
// resources/g850/ mirrors the repository's layout, so the docs' relative links still work:
//   docs/{g850,pkforth,platforms,processors,cli} (the guides; their links to other files go to GitHub),
//   Sharp-PC-G850VS/{inc,examples}, Sharp-PC-G850VS/roms/SHA1SUMS
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const PKG = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const REPO = path.dirname(PKG);
const OUT = path.join(PKG, "resources", "g850");

const COPY = [
    ["docs/g850", /\.md$/],
    ["docs/pkforth", /\.md$/],
    ["docs/platforms", /\.md$/],
    ["docs/processors", /\.md$/],
    ["docs/cli", /\.(md|png)$/],
    ["Sharp-PC-G850VS/inc", /\.inc$/],
    ["Sharp-PC-G850VS/examples/asm", /\.(asm|md)$/],
    ["Sharp-PC-G850VS/examples/forth", /\.(fs|md)$/],
    ["Sharp-PC-G850VS/examples/basic", /\.(bas|md|txt)$/],     // with LICENSES/ (programs by other authors)
    ["Sharp-PC-G850VS/examples", /^README\.md$/, false],
    ["Sharp-PC-G850VS/roms", /^(SHA1SUMS|README\.md)$/, false],
];

if (!fs.existsSync(path.join(REPO, "Sharp-PC-G850VS"))) {
    if (fs.existsSync(OUT)) process.exit(0);          // an installed package: resources are already in it
    console.error("sync: the kit (../Sharp-PC-G850VS) is not here and resources/ is empty");
    process.exit(1);
}

function copyDir(from, to, re, deep = true) {
    let n = 0;
    for (const e of fs.readdirSync(from, { withFileTypes: true })) {
        const s = path.join(from, e.name), d = path.join(to, e.name);
        if (e.isDirectory()) { if (deep) n += copyDir(s, d, re, deep); continue; }
        if (!re.test(e.name)) continue;
        fs.mkdirSync(to, { recursive: true });
        fs.copyFileSync(s, d);
        n++;
    }
    return n;
}

fs.rmSync(OUT, { recursive: true, force: true });
let total = 0;
for (const [dir, re, deep] of COPY) total += copyDir(path.join(REPO, dir), path.join(OUT, dir), re, deep !== false);
console.log(`sync: ${total} files into resources/g850/`);
