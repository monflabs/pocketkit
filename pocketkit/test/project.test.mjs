// End to end: a new project, its test, build, examples, refresh, keys, ref.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { TMP, pocket } from "./helpers.mjs";
import { findTool } from "../src/core/tools.mjs";

const haveTools = ["pkforth", "z80asm", "rt850"].every((t) => findTool(t));

test("a Forth project from new to build", { skip: !haveTools && "the native tools are not here" }, () => {
    let r = pocket(["new", "proj", "--no-git"]);
    assert.equal(r.status, 0, r.out);
    const root = path.join(TMP, "proj");
    for (const f of ["pocket.json", "src/main.fs", "inc/g850.inc", "AGENTS.md", "CLAUDE.md", ".claude/skills/g850-pkforth/SKILL.md",
                     ".pocket/docs/g850/00-introduction.md", ".pocket/docs/pkforth/05-words.md", ".gitignore"])
        assert.ok(fs.existsSync(path.join(root, f)), f);
    r = pocket(["setup", "--own-machine"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["test", "-v"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /\|144 +\|/);
    r = pocket(["build"], root);
    assert.match(r.out, /USER0AFF/);                // 0967h + 386 bytes of stacks
    assert.ok(fs.readFileSync(path.join(root, "build", "main.hex"), "utf8").endsWith(":00000001FF\r\n"));
    r = pocket(["add", "hi", "--asm"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["examples", "add", "loan", "exd_putstr"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["test"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /4\/4 passed/);
    fs.appendFileSync(path.join(root, "inc", "g850mac.inc"), "; mine\n");
    // a project made by an older pocket has its guide in .pocket/Sharp-PC-G850VS/docs/: refresh
    // removes what pocket installed there, and leaves a file it does not know
    const old = ".pocket/Sharp-PC-G850VS/docs/00-introduction.md";
    fs.mkdirSync(path.join(root, path.dirname(old)), { recursive: true });
    fs.writeFileSync(path.join(root, old), "old guide\n");
    fs.writeFileSync(path.join(root, ".pocket", "notes.txt"), "mine\n");
    const mf = path.join(root, ".pocket", "manifest.json");
    const m = JSON.parse(fs.readFileSync(mf, "utf8"));
    m.files[old] = "0".repeat(40);
    fs.writeFileSync(mf, JSON.stringify(m));
    r = pocket(["refresh"], root);
    assert.match(r.out, /\.pocket\/: 1 removed/);
    assert.ok(!fs.existsSync(path.join(root, ".pocket", "Sharp-PC-G850VS", "docs")), "the old folder is gone");
    assert.ok(fs.existsSync(path.join(root, ".pocket", "notes.txt")));
    assert.ok(fs.existsSync(path.join(root, ".pocket", "docs", "g850", "00-introduction.md")));
    assert.match(r.out, /kept inc\/g850mac\.inc/);
    assert.ok(fs.existsSync(path.join(root, "inc", "g850mac.inc.new")));
    assert.match(fs.readFileSync(path.join(root, "inc", "g850mac.inc"), "utf8"), /; mine/);
    assert.equal(pocket(["keys", "PRINT 1"], root).out.trim(), "39 05 31 16 06 1E 2C");
    assert.match(pocket(["ref", "PUTSTR"], root).out, /0BFF1h/);
    r = pocket(["run", "--no-run"], root);
    if (findTool("g800")) assert.ok(fs.existsSync(path.join(root, "build", "run", "g800user.txt")), r.out);
});

test("a failing test is reported and sets the exit status", { skip: !haveTools && "the native tools are not here" }, () => {
    const root = path.join(TMP, "proj");
    fs.writeFileSync(path.join(root, "src", "bad.fs"), '\\ expect text 0 "NO"\n: MAIN ." YES" ;\n');
    const r = pocket(["test", "src/bad.fs"], root);
    assert.equal(r.status, 1);
    assert.match(r.out, /line 0: got "YES", want "NO"/);
});

test("pocket add with an example's name says it is not the example; a name in src/ and examples/ must be told apart", () => {
    const dir = fs.mkdtempSync(path.join(TMP, "same-"));
    assert.equal(pocket(["new", "p"], dir).status, 0);
    const p = path.join(dir, "p");
    const add = pocket(["add", "mandel"], p);
    assert.equal(add.status, 0);
    assert.match(add.out, /Created src\/mandel\.fs/);
    assert.match(add.out, /not the example mandel/);
    assert.match(add.out, /examples add mandel/);
    assert.equal(pocket(["examples", "add", "mandel"], p).status, 0);
    const both = pocket(["build", "mandel"], p);
    assert.notEqual(both.status, 0);
    assert.match(both.out, /in both src\/ and examples\/: give src\/mandel or examples\/mandel/);
    const size = (name) => Number(pocket(["build", name], p).out.match(/mandel: (\d+) bytes/)?.[1]);
    const example = size("examples/mandel"), mine = size("src/mandel");
    assert.ok(example > mine && mine > 0, `the example: ${example} bytes, src/mandel: ${mine}`);
    fs.rmSync(path.join(p, "src", "mandel.fs"));
    assert.equal(size("mandel"), example);     // the example, once it is the only one
    assert.doesNotMatch(pocket(["add", "mything"], p).out, /not the example/);
});

test("an example in two languages: examples add copies both, unless a kind or an extension picks one; new asks which", () => {
    const dir = fs.mkdtempSync(path.join(TMP, "twolang-"));
    assert.equal(pocket(["new", "p"], dir).status, 0);
    const p = path.join(dir, "p"), ex = path.join(p, "examples");
    const files = () => fs.readdirSync(ex).sort().join(" ");
    assert.equal(pocket(["examples", "add", "sieve", "--basic"], p).status, 0);
    assert.equal(files(), "sieve.bas");
    assert.equal(pocket(["examples", "add", "sieve.fs"], p).status, 0);
    assert.equal(files(), "sieve.bas sieve.fs");
    fs.rmSync(ex, { recursive: true });
    const both = pocket(["examples", "add", "sieve"], p);
    assert.equal(both.status, 0);
    assert.match(both.out, /examples\/sieve\.fs\n {2}examples\/sieve\.bas/);
    const ask = pocket(["new", "q", "--example", "sieve"], dir);
    assert.notEqual(ask.status, 0);
    assert.match(ask.out, /sieve is an example in forth and basic: give --lang forth or --lang basic/);
    assert.match(pocket(["new", "r", "--example", "sieve", "--lang", "basic"], dir).out, /\(basic\): src\/sieve\.bas/);
});
