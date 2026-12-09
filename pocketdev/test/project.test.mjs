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
                     ".pocket/Sharp-PC-G850VS/docs/00-introduction.md", ".pocket/pkforth/docs/05-words.md", ".gitignore"])
        assert.ok(fs.existsSync(path.join(root, f)), f);
    r = pocket(["setup"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["test", "-v"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /\|144 +\|/);
    r = pocket(["build"], root);
    assert.match(r.out, /USER0BFF/);
    assert.ok(fs.readFileSync(path.join(root, "build", "main.hex"), "utf8").endsWith(":00000001FF\r\n"));
    r = pocket(["add", "hi", "--asm"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["examples", "add", "loan", "exd_putstr"], root);
    assert.equal(r.status, 0, r.out);
    r = pocket(["test"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /4\/4 passed/);
    fs.appendFileSync(path.join(root, "inc", "g850mac.inc"), "; mine\n");
    r = pocket(["refresh"], root);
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
