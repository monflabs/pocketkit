// Files pocketkit installs into a project (include files, docs, skills, AGENTS.md), with the hash
// of what was installed, so that "pocket refresh" can tell the files the user changed.
import fs from "node:fs";
import path from "node:path";
import { sha1, mkdirp, exists } from "./util.mjs";

const FILE = path.join(".pocket", "manifest.json");

export function read(root) {
    const p = path.join(root, FILE);
    return exists(p) ? JSON.parse(fs.readFileSync(p, "utf8")) : { files: {} };
}

export function write(root, m) {
    mkdirp(path.join(root, ".pocket"));
    const files = Object.fromEntries(Object.entries(m.files).sort(([a], [b]) => a.localeCompare(b)));
    fs.writeFileSync(path.join(root, FILE), JSON.stringify({ ...m, files }, null, 1) + "\n");
}

/**
 * Install files = [{ to: "inc/g850.inc", data: Buffer }].
 * A file that is missing, or unchanged since it was installed, is written. A file the user
 * changed is kept: the new version goes next to it as NAME.new, unless force.
 * Returns { written, kept, same } lists of paths.
 */
export function install(root, files, { force = false, onlyNew = false } = {}) {
    const m = read(root);
    const res = { written: [], kept: [], same: [] };
    for (const { to, data } of files) {
        const p = path.join(root, to);
        const h = sha1(data);
        if (exists(p)) {
            const cur = sha1(fs.readFileSync(p));
            if (cur === h) { m.files[to] = h; res.same.push(to); continue; }
            if (onlyNew || (!force && m.files[to] !== cur)) {     // changed by the user (or not ours)
                if (!onlyNew) fs.writeFileSync(p + ".new", data);
                res.kept.push(to);
                continue;
            }
        }
        mkdirp(path.dirname(p));
        fs.writeFileSync(p, data);
        m.files[to] = h;
        res.written.push(to);
    }
    write(root, m);
    return res;
}

/**
 * Remove the files under prefix (e.g. ".pocket/") that pocketkit installed before and does not
 * install any more (keep: the paths it installs now), with the folders they leave empty. Only
 * files in the manifest are touched. Returns the removed paths.
 */
export function prune(root, prefix, keep) {
    const m = read(root);
    const want = new Set(keep);
    const removed = [];
    for (const f of Object.keys(m.files)) {
        if (!f.startsWith(prefix) || want.has(f) || f === FILE.split(path.sep).join("/")) continue;
        const p = path.join(root, f);
        if (exists(p)) fs.rmSync(p);
        delete m.files[f];
        removed.push(f);
        for (let d = path.dirname(p); d.startsWith(path.join(root, prefix)) && d !== path.join(root, prefix.replace(/\/$/, "")); d = path.dirname(d)) {
            if (fs.readdirSync(d).length) break;
            fs.rmdirSync(d);
        }
    }
    write(root, m);
    return removed;
}
