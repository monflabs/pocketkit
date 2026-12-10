// Running a program in g800, the emulator with a window (ported from Sharp-PC-G850VS/tools/play.py):
// the program is put at 0100h in the RAM of a machine with MON USERxxxx done, saved as g800's RAM
// file (Intel HEX of 0040h-7FFFh); g800 starts in build/run with its own settings there, since it
// reads ./.g800config before ~/.g800config.
import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";
import { fail, mkdirp } from "../../core/util.mjs";
import { tool, g800Config } from "../../core/tools.mjs";
import { ihex } from "../../core/ihex.mjs";
import { romDir } from "./rom.mjs";
import { userSnapshot } from "./rt850.mjs";

export function prepare(program, userEnd, runDir) {
    const ram = Buffer.from(fs.readFileSync(userSnapshot(userEnd)).subarray(0, 0x8000));
    ram[0x7964] = 0;                     // no "ALL RESET" blink from the cold boot
    program.copy(ram, 0x100);
    return prepareRam(ram, runDir);
}

/** g800's settings and RAM file (ram: 0000h-7FFFh) in runDir: { g800, ramFile }. */
export function prepareRam(ram, runDir) {
    mkdirp(runDir);
    const ramFile = path.join(runDir, "g800user.txt");
    fs.writeFileSync(ramFile, ihex(ram.subarray(0x40, 0x8000), 0x40));
    const g800 = tool("g800");
    const src = g800Config(g800);
    if (!src) fail(`g800config.en is not next to g800 (${g800})`);
    let text = fs.readFileSync(src, "latin1");
    const paths = { rom_dir: g800Path(romDir(), runDir), ram_path: g800Path(ramFile, runDir) };
    for (const [key, value] of [["machine", "PC-G850VS"], ["rom_dir", paths.rom_dir], ["ram_path", paths.ram_path], ["on", "f9"]]) {
        const re = new RegExp(`^${key}\\t.*$`, "m");
        text = re.test(text) ? text.replace(re, () => `${key}\t${value}`) : text + `${key}\t${value}\n`;
    }
    fs.writeFileSync(path.join(runDir, ".g800config"), text, "latin1");
    return { g800, ramFile };
}

// g800 keeps each setting in 128 bytes (conf.h: char value[128]): a longer path is cut, and g800
// then starts with an empty memory, without an error. g800 runs in runDir, so a path relative to it
// is used when it is shorter.
export const G800_VALUE_MAX = 127;
export function g800Path(p, runDir) {
    const rel = path.relative(runDir, p);
    const best = rel.length < p.length ? rel : p;
    if (Buffer.byteLength(best) > G800_VALUE_MAX)
        fail(`g800 cannot use this path, longer than ${G800_VALUE_MAX} bytes: ${best}\n` +
             `Move the project, or the ROM image (POCKET_ROMS), to a shorter path.`);
    return best;
}

export function launch(g800, runDir) {
    return new Promise((resolve) => {
        const p = spawn(g800, [], { cwd: runDir, stdio: "inherit" });
        p.on("error", (e) => { console.error(`g800 did not start: ${e.message}`); resolve(1); });
        p.on("exit", (code) => resolve(code ?? 0));
    });
}
