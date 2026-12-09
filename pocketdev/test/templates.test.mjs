// The agent files name pocket commands and docs paths: check that they all exist.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { PKG, BIN } from "./helpers.mjs";
import { walk } from "../src/core/util.mjs";

const TPL = path.join(PKG, "templates", "g850");
const texts = walk(TPL).filter((f) => f.endsWith(".md")).map((f) => [f, fs.readFileSync(path.join(TPL, f), "utf8")]);
const commands = new Set([...fs.readFileSync(BIN, "utf8").matchAll(/^\s+(\w+): cmd\w+/gm)].map((m) => m[1]).concat(["pkforth"]));
for (const m of fs.readFileSync(BIN, "utf8").matchAll(/(\w+): cmd\w+/g)) commands.add(m[1]);

test("every pocket command the agent files name exists", () => {
    for (const [f, t] of texts)
        for (const m of t.matchAll(/`pocket (\w+)/g)) assert.ok(commands.has(m[1]), `${f}: pocket ${m[1]}`);
});

test("every .pocket/ path the agent files name is installed", () => {
    for (const [f, t] of texts)
        for (const m of t.matchAll(/\.pocket\/([\w./-]+\.md)/g))
            assert.ok(fs.existsSync(path.join(PKG, "resources", "g850", m[1])), `${f}: .pocket/${m[1]}`);
});
