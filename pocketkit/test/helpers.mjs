import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

export const PKG = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
export const BIN = path.join(PKG, "bin", "pocket.mjs");
export const TMP = fs.mkdtempSync(path.join(os.tmpdir(), "pocketkit-test-"));
// one cache (ROM image, snapshots) for the whole run, never the user's own ~/.pocketkit
process.env.POCKETKIT_HOME = process.env.POCKETKIT_TEST_HOME || path.join(TMP, "home");

export function pocket(args, cwd = TMP, env = process.env) {
    const r = spawnSync(process.execPath, [BIN, ...args], { cwd, encoding: "utf8", env });
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") };
}
