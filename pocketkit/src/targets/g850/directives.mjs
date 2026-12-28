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

const FORMATS = ["f32", "f32-stack", "f64", "f64-stack", "bcd"];      // pkforth's --float

export function parseForth(text) {
    const spec = { expect: [], setup: [], pkforth: [], error: false, messages: [], floats: [], otherFamily: false };
    for (const line of text.split(/\r?\n/)) {
        const m = /^\s*\\\s+(\w+)\b\s*(.*?)\s*$/.exec(line);
        if (!m) continue;
        const [, k, v] = m;
        if (k === "expect") spec.expect.push(v);
        else if (k === "setup") spec.setup.push(v);
        else if (k === "pkforth") spec.pkforth.push(...v.split(/\s+/).filter(Boolean));
        else if (k === "error") { spec.error = true; if (v) spec.messages.push(v); }
        // "\ family 8086": a test only for that family of processors
        else if (k === "family" && v) spec.otherFamily = v !== MACHINE.family;
        // "\ floats f64 f64-stack": a test written for these float formats (pkforth/tests/run_tests.py)
        else if (k === "floats" && v && v.split(/\s+/).every((f) => FORMATS.includes(f))) spec.floats = v.split(/\s+/);
    }
    spec.expect = selectExpects(spec.expect);
    return spec;
}

// The PC-G850's processor, for the qualifiers of pkforth's test files
const MACHINE = { cells: 16, bigEndian: false, cpu: "z80", family: "z80" };

/**
 * The expectations that apply to this machine, without their qualifiers, as pkforth/tests/run_tests.py
 * reads them: "cells=24,32 text ...", "endian=big ...", "cpu=z80,ez80 ..." apply only there, and a
 * qualified text line that applies replaces the plain one of its row.
 */
export function selectExpects(expects, m = MACHINE) {
    const out = [];
    for (let v of expects) {
        let applies = true, qual = false, q;
        while ((q = /^(cells|endian|cpu)=(\S+)\s+(.*)$/.exec(v))) {
            const [, key, val, rest] = q;
            v = rest;
            qual = true;
            if (key === "cells") {
                if (!/^\d+(,\d+)*$/.test(val)) throw new Error("bad qualifier cells=" + val);
                applies &&= val.split(",").map(Number).includes(m.cells);
            } else if (key === "cpu") applies &&= val.split(",").includes(m.cpu);
            else {
                if (val !== "big" && val !== "little") throw new Error("bad qualifier endian=" + val);
                applies &&= m.bigEndian === (val === "big");
            }
        }
        if (applies) out.push({ qual, v });
    }
    const rows = new Set(out.filter((e) => e.qual && e.v.split(/\s+/)[0] === "text").map((e) => e.v.split(/\s+/)[1]));
    return out.filter((e) => e.qual || e.v.split(/\s+/)[0] !== "text" || !rows.has(e.v.split(/\s+/)[1])).map((e) => e.v);
}

export function read(path) { return fs.readFileSync(path, "utf8"); }
