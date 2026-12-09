// The PC-G850V(S) target: what a project gets, and the machine's tools.
import fs from "node:fs";
import path from "node:path";
import { PKG, walk } from "../../core/util.mjs";

export const name = "g850";
export const title = "Sharp PC-G850V / PC-G850VS";
export const RES = path.join(PKG, "resources", "g850");
export const KIT = path.join(RES, "Sharp-PC-G850VS");
const TPL = path.join(PKG, "templates", "g850");

export const defaults = { lang: "forth", org: "0100", testUser: "3FFF", runUser: "3FFF" };

const read = (p) => fs.readFileSync(p);

/** The files a project gets, by group: [{ to, data }]. Paths use "/". */
export function files(groups = ["inc", "docs", "agents"]) {
    const out = [];
    if (groups.includes("inc"))
        for (const f of fs.readdirSync(path.join(KIT, "inc"))) out.push({ to: `inc/${f}`, data: read(path.join(KIT, "inc", f)) });
    if (groups.includes("docs"))
        for (const f of walk(RES)) out.push({ to: `.pocket/${f}`, data: read(path.join(RES, f)) });
    if (groups.includes("agents")) {
        out.push({ to: "AGENTS.md", data: read(path.join(TPL, "AGENTS.md")) });
        out.push({ to: "CLAUDE.md", data: read(path.join(TPL, "CLAUDE.md")) });
        for (const f of walk(path.join(TPL, "skills"))) out.push({ to: `.claude/skills/${f}`, data: read(path.join(TPL, "skills", f)) });
    }
    return out;
}

/** A new source file from the template, for NAME. */
export function source(lang, nameOf, file) {
    const t = fs.readFileSync(path.join(TPL, lang === "asm" ? "main.asm" : "main.fs"), "utf8");
    return t.replaceAll("{{NAME}}", nameOf).replaceAll("{{FILE}}", file)
            .replaceAll("{{UNAME}}", nameOf.toUpperCase().replace(/[^A-Z0-9 ]/g, " ").slice(0, 13).trimEnd());
}

export function gitignore() { return fs.readFileSync(path.join(TPL, "gitignore")); }

/** The kit's examples: [{ name, lang, path, summary }]. */
export function examples() {
    const out = [];
    for (const [lang, dir, ext] of [["forth", "forth", ".fs"], ["asm", "asm", ".asm"]]) {
        const d = path.join(KIT, "examples", dir);
        for (const f of fs.readdirSync(d).filter((x) => x.endsWith(ext)).sort())
            out.push({ name: f.slice(0, -ext.length), lang, path: path.join(d, f), summary: summary(path.join(d, f)) });
    }
    return out;
}

/** The first line of a file's header comment, without its program name (as play.py shows it). */
function summary(p) {
    for (const line of fs.readFileSync(p, "utf8").split("\n")) {
        const m = /^\s*(\\|;)\s*(.*\S)/.exec(line);
        if (m && !m[2].startsWith("@")) return p.endsWith(".fs") ? m[2].replace(/^[A-Z0-9_]+:\s*/, "") : m[2];
    }
    return "";
}
