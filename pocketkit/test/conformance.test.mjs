// pocketkit against the kit's Python tools: every guide example passes as tools/runex.py runs it,
// with the same bytes, and the Forth applications build to the same files as tools/g850build.py.
// Runs only inside the repository, with the native tools built.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { TMP, pocket } from "./helpers.mjs";
import { REPO, findTool } from "../src/core/tools.mjs";

const skip = !REPO ? "not in the repository" : !["pkforth", "z80asm", "rt850"].every((t) => findTool(t)) && "the native tools are not here";
const KIT = REPO && path.join(REPO, "Sharp-PC-G850VS");

test("all assembly examples pass, with runex's bytes", { skip, timeout: 600000 }, () => {
    const root = path.join(TMP, "conf");
    assert.equal(pocket(["new", "conf", "--no-git", "--no-agents"]).status, 0);
    pocket(["setup", "--own-machine"], root);
    const asm = fs.readdirSync(path.join(KIT, "examples", "asm")).filter((f) => f.endsWith(".asm"));
    const r = pocket(["test", ...asm.map((f) => path.join(KIT, "examples", "asm", f))], root);
    assert.equal(r.status, 0, r.out.split("\n").filter((l) => /FAIL|^ {6}/.test(l)).join("\n"));
    assert.match(r.out, new RegExp(`${asm.length}/${asm.length} passed`));
    const runexOut = path.join(KIT, "build", "examples");
    if (fs.existsSync(runexOut))
        for (const f of asm) {
            const ref = path.join(runexOut, f.replace(/\.asm$/, ".bin"));
            // only a runex build newer than its source
            const fresh = fs.existsSync(ref) && fs.statSync(ref).mtimeMs >= fs.statSync(path.join(KIT, "examples", "asm", f)).mtimeMs;
            if (fresh) assert.deepEqual(fs.readFileSync(path.join(root, "build", "test", f.replace(/\.asm$/, ".bin"))), fs.readFileSync(ref), f);
        }
});

test("the Forth applications build to g850build.py's files", { skip, timeout: 600000 }, () => {
    const root = path.join(TMP, "conf");
    const py = spawnSync("python3", ["--version"]);
    for (const f of fs.readdirSync(path.join(KIT, "examples", "forth")).filter((x) => x.endsWith(".fs"))) {
        const src = path.join(KIT, "examples", "forth", f), nm = f.slice(0, -3);
        assert.equal(pocket(["build", src], root).status, 0, f);
        if (py.status !== 0) continue;
        const out = path.join(TMP, "g850build");
        fs.mkdirSync(out, { recursive: true });
        const g = spawnSync("python3", [path.join(KIT, "tools", "g850build.py"), src], { cwd: KIT, encoding: "utf8" });
        assert.equal(g.status, 0, g.stderr);
        for (const ext of [".bin", ".hex"])
            assert.deepEqual(fs.readFileSync(path.join(root, "build", nm + ext)), fs.readFileSync(path.join(KIT, "build", nm + ext)), nm + ext);
        // the listing: g850build.py writes the system's line endings (CR LF on Windows), pocket LF everywhere
        const text = (p) => fs.readFileSync(p, "latin1").replace(/\r\n/g, "\n");
        assert.equal(text(path.join(root, "build", nm + ".txt")), text(path.join(KIT, "build", nm + ".txt")), nm + ".txt");
    }
});

test("the kit's and pkforth's Forth tests pass", { skip, timeout: 600000 }, () => {
    const root = path.join(TMP, "conf");
    const files = [path.join(KIT, "forth", "tests"), path.join(REPO, "pkforth", "tests")]
        .flatMap((d) => fs.readdirSync(d).filter((f) => f.endsWith(".fs")).map((f) => path.join(d, f)))
        // pkforth's tests of another target (\ pkforth --target z80) are not PC-G850 programs: pocket
        // refuses a --target other than the project's
        .filter((f) => !/^\s*\\\s+pkforth\b.*--target/m.test(fs.readFileSync(f, "utf8")));
    const r = pocket(["test", "--user", "1FFF", ...files], root);
    assert.equal(r.status, 0, r.out.split("\n").filter((l) => /FAIL|^ {6}/.test(l)).join("\n"));
});
