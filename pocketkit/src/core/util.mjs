// Small helpers shared by every command.
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { fileURLToPath } from "node:url";

export const PKG = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
export const VERSION = JSON.parse(fs.readFileSync(path.join(PKG, "package.json"), "utf8")).version;
export const EXE = process.platform === "win32" ? ".exe" : "";

/** How the user typed pocket: "npx @pocketkit/cli" when npx runs it from its cache (no pocket command
 * exists then), "npx pocket" from a project's own devDependency, else "pocket". */
export function invokedAs() {
    if (process.env.npm_command !== "exec") return "pocket";
    return PKG.split(path.sep).includes("_npx") ? "npx @pocketkit/cli" : "npx pocket";
}

/** An error the CLI prints without a stack trace. */
export class UserError extends Error {}
export function fail(msg) { throw new UserError(msg); }

export function sha1(data) { return crypto.createHash("sha1").update(data).digest("hex"); }
export function sha256(data) { return crypto.createHash("sha256").update(data).digest("hex"); }

export function exists(p) { try { fs.accessSync(p); return true; } catch { return false; } }
export function isFile(p) { try { return fs.statSync(p).isFile(); } catch { return false; } }
export function mkdirp(p) { fs.mkdirSync(p, { recursive: true }); return p; }
export function mtime(p) { try { return fs.statSync(p).mtimeMs; } catch { return 0; } }

/** Hexadecimal as the tools write it: "0100", "0x100", "100h" or "$100". */
export function parseHex(s) {
    const t = String(s).trim().toLowerCase().replace(/^0x|^\$|h$/g, "");
    if (!/^[0-9a-f]+$/.test(t)) fail(`not a hexadecimal number: ${s}`);
    return parseInt(t, 16);
}

/** A number as pkforth reads it: decimal, or hex written 0x.., ..h or $.. */
export function parseNum(s) {
    const t = String(s).trim().toLowerCase();
    if (/^0x[0-9a-f]+$/.test(t)) return parseInt(t.slice(2), 16);
    if (/^\$[0-9a-f]+$/.test(t)) return parseInt(t.slice(1), 16);
    if (/^[0-9a-f]+h$/.test(t)) return parseInt(t.slice(0, -1), 16);
    if (/^\d+$/.test(t)) return parseInt(t, 10);
    fail(`not a number: ${s}`);
}

export function hex4(n) { return n.toString(16).toUpperCase().padStart(4, "0"); }
export function hex2(n) { return n.toString(16).toUpperCase().padStart(2, "0"); }

/** Walk a folder; returns paths relative to it, with "/" separators. */
export function walk(dir, base = dir, out = []) {
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
        const p = path.join(dir, e.name);
        if (e.isDirectory()) walk(p, base, out);
        else out.push(path.relative(base, p).split(path.sep).join("/"));
    }
    return out.sort();
}

export function rel(p) {
    const r = path.relative(process.cwd(), p);
    return r && !r.startsWith("..") ? r : p;
}
