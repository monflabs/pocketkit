// The PC-G850VS ROM image: Sharp's firmware, never distributed with pocketkit. "pocket setup"
// downloads it from a pinned PockEmul commit and checks every file against SHA1SUMS
// (ported from Sharp-PC-G850VS/roms/fetch.py). A copy in the repository is used when present.
// The download needs the user's word that they own the machine: asked in a terminal, or given
// with --own-machine.
import fs from "node:fs";
import path from "node:path";
import readline from "node:readline/promises";
import { PKG, sha1, exists, mkdirp, fail } from "../../core/util.mjs";
import { home } from "../../core/home.mjs";
import { REPO } from "../../core/tools.mjs";

export const URL = "https://raw.githubusercontent.com/matsumo/PockEmul/" +
    "f151af4e93a3b49fb49500e69f0c60914efa6ae1/resources/G850V/";
const SUMS = path.join(PKG, "resources", "g850", "Sharp-PC-G850VS", "roms", "SHA1SUMS");

export function romDir() { return process.env.POCKET_ROMS || home("g850", "roms"); }

export function sums() {
    const out = {};
    for (const line of fs.readFileSync(SUMS, "utf8").split("\n")) {
        const [h, name] = line.trim().split(/\s+/);
        if (name) out[name] = h;
    }
    return out;
}

function good(dir, name, h) {
    const p = path.join(dir, name);
    return exists(p) && sha1(fs.readFileSync(p)) === h;
}

export function romOk(dir = romDir()) {
    return Object.entries(sums()).every(([n, h]) => good(dir, n, h));
}

function ownDumpHelp(dir) {
    return `To use a dump of your own machine instead, put base.bin and rom00.bin to rom15.bin in\n` +
           `  ${dir}\n(or set POCKET_ROMS to their folder), then run pocket setup again.`;
}

/** The user's word that they own a PC-G850V(S), before downloading Sharp's firmware. */
async function confirmOwnership(dir, own, log) {
    if (own) return;
    const why = `The ROM image is Sharp's firmware, protected by copyright: pocketkit does not include it.\n` +
                `pocket setup can download a copy from the PockEmul project, for owners of a PC-G850V or\n` +
                `PC-G850VS only. ${ownDumpHelp(dir)}`;
    if (!process.stdin.isTTY)
        fail(`${why}\nIf you own one, run pocket setup --own-machine to confirm it and download the image.`);
    log(why);
    const rl = readline.createInterface({ input: process.stdin, output: process.stdout });
    let answer = "";                     // Ctrl-D or Ctrl-C at the question: no
    try { answer = (await rl.question("Do you own a PC-G850V or PC-G850VS? [y/N] ")).trim().toLowerCase(); }
    catch { console.log(); }
    finally { rl.close(); }
    if (answer !== "y" && answer !== "yes") fail("nothing was downloaded. " + ownDumpHelp(dir));
}

/** Make sure the ROM image is in romDir(); returns how it got there. own: the user confirmed,
 * with --own-machine, that they own the machine. */
export async function ensureRom(log = console.log, { own = false } = {}) {
    const dir = romDir();
    const want = sums();
    if (romOk(dir)) return "present";
    mkdirp(dir);
    const repo = REPO && path.join(REPO, "Sharp-PC-G850VS", "roms");
    if (repo && romOk(repo)) {
        for (const n of Object.keys(want)) fs.copyFileSync(path.join(repo, n), path.join(dir, n));
        return "copied from the repository";
    }
    await confirmOwnership(dir, own, log);
    log(`Downloading the PC-G850VS ROM image (Sharp's firmware) from the PockEmul project:\n  ${URL}`);
    const data = {};
    for (const [name, h] of Object.entries(want)) {
        const r = await fetch(URL + name);
        if (!r.ok) fail(`download failed: ${name}: HTTP ${r.status}`);
        data[name] = Buffer.from(await r.arrayBuffer());
        if (sha1(data[name]) !== h) fail(`download failed: ${name} does not match its SHA-1; nothing was installed`);
    }
    for (const [name, d] of Object.entries(data)) fs.writeFileSync(path.join(dir, name), d);
    return "downloaded";
}

let banks = null;
export function loadBanks() {
    if (!banks) {
        if (!romOk()) fail(`the ROM image is missing: run "pocket setup"`);
        banks = [];
        for (let i = 0; i < 0x16; i++) banks.push(fs.readFileSync(path.join(romDir(), `rom${i.toString(16).padStart(2, "0")}.bin`)));
    }
    return banks;
}
