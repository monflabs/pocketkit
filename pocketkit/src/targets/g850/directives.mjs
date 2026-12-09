// Test directives written in the source as comments.
//   assembly:  "; @word args"   (Sharp-PC-G850VS/tools/runex.py)
//   Forth:     "\ word args"    for expect, setup, pkforth, error (pkforth/tests/run_tests.py)
import fs from "node:fs";

export function parseAsm(text) {
    const spec = { setup: [], keys: [], expect: [], snapshot: "user", max: "4000000", timer: false, jump: false };
    for (const line of text.split(/\r?\n/)) {
        const m = /^\s*;\s*@(\w+)\s*(.*?)\s*$/.exec(line);
        if (!m) continue;
        const [, k, v] = m;
        if (k === "setup") spec.setup.push(v);
        else if (k === "keys") spec.keys.push(...v.split(/\s+/).filter(Boolean));
        else if (k === "expect") spec.expect.push(v);
        else if (k === "snapshot" || k === "max") spec[k] = v;
        else if (k === "timer" || k === "jump") spec[k] = true;
    }
    return spec;
}

export function parseForth(text) {
    const spec = { expect: [], setup: [], pkforth: [], error: false, messages: [] };
    for (const line of text.split(/\r?\n/)) {
        const m = /^\s*\\\s+(\w+)\b\s*(.*?)\s*$/.exec(line);
        if (!m) continue;
        const [, k, v] = m;
        if (k === "expect") spec.expect.push(v);
        else if (k === "setup") spec.setup.push(v);
        else if (k === "pkforth") spec.pkforth.push(...v.split(/\s+/).filter(Boolean));
        else if (k === "error") { spec.error = true; if (v) spec.messages.push(v); }
    }
    return spec;
}

export function read(path) { return fs.readFileSync(path, "utf8"); }
