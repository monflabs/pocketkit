// The target comes from pocket.json, and so do the options pocket gives the tools.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { TMP, pocket } from "./helpers.mjs";
import { findTool } from "../src/core/tools.mjs";
import { TARGETS, REQUIRED } from "../src/targets/index.mjs";

const haveTools = ["pkforth", "z80asm"].every((t) => findTool(t));

function project(name, cfg) {
    const root = path.join(TMP, name);
    fs.mkdirSync(path.join(root, "src"), { recursive: true });
    fs.writeFileSync(path.join(root, "pocket.json"), JSON.stringify(cfg, null, 2));
    return root;
}

test("every target has the whole interface", () => {
    for (const [name, t] of Object.entries(TARGETS)) {
        assert.equal(t.name, name);
        for (const k of REQUIRED) assert.ok(k in t, `${name} has no ${k}`);
    }
});

test("an unknown target in pocket.json, or a --target that is not the project's, is an error", () => {
    const root = project("tgt-unknown", { target: "pc1500", main: "src/main.fs" });
    for (const cmd of [["build"], ["test"], ["doctor"], ["keys", "A"], ["pkforth", "--version"]]) {
        const r = pocket(cmd, root);
        assert.notEqual(r.status, 0, cmd.join(" "));
        assert.match(r.out, /unknown target pc1500: one of g850/, cmd.join(" "));
    }
    const g = project("tgt-g850", { target: "g850", main: "src/main.fs" });
    const r = pocket(["keys", "A", "--target", "pc1500"], g);
    assert.notEqual(r.status, 0);
    assert.match(r.out, /this project's target is g850/);
    assert.match(pocket(["doctor"], TMP).out, /target g850 .*the default/);
    assert.match(pocket(["keys", "A", "--target", "pc1500"], TMP).out, /unknown target pc1500/);
});

test("pocket.json's pkforth and z80asm options reach the tools", { skip: !haveTools && "the native tools are not here" }, () => {
    const root = project("tgt-opts", { target: "g850", main: "src/main.fs", org: "0100", pkforth: ["--dstack", "512"], z80asm: ["-DANSWER=42"] });
    fs.writeFileSync(path.join(root, "src", "main.fs"), ": MAIN 1 DROP ;\n");
    fs.writeFileSync(path.join(root, "src", "a.asm"), "    org 0100h\n    defb ANSWER\n    ret\n");
    let r = pocket(["build"], root);
    assert.equal(r.status, 0, r.out);
    assert.match(r.out, /this includes 642 bytes for pkforth's stacks/);     // 512 + 128 + 2 (no float stack without --float bcd)
    r = pocket(["build", "a"], root);
    assert.equal(r.status, 0, r.out);
    assert.deepEqual([...fs.readFileSync(path.join(root, "build", "a.bin"))], [42, 0xc9]);
    // pocket pkforth: the target's --target and the project's options come first
    r = pocket(["pkforth", "--version"], root);
    assert.equal(r.status, 0, r.out);
    // a --target among the build options is refused: the project's target decides
    fs.writeFileSync(path.join(root, "pocket.json"), JSON.stringify({ target: "g850", main: "src/main.fs", pkforth: ["--target", "z80"] }));
    r = pocket(["build"], root);
    assert.notEqual(r.status, 0);
    assert.match(r.out, /pkforth's --target comes from the project's target \(g850\)/);
});
