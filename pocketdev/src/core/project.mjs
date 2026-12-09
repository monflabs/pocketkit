// pocket.json: the project's settings. Found in the current folder or above.
import fs from "node:fs";
import path from "node:path";
import { fail, exists } from "./util.mjs";

export const CONFIG = "pocket.json";

export function findRoot(start = process.cwd()) {
    let d = path.resolve(start);
    for (;;) {
        if (exists(path.join(d, CONFIG))) return d;
        const up = path.dirname(d);
        if (up === d) return null;
        d = up;
    }
}

export function load(start) {
    const root = findRoot(start);
    if (!root) fail(`no ${CONFIG} here or above: create a project with "pocket new NAME", or cd into one`);
    const cfg = JSON.parse(fs.readFileSync(path.join(root, CONFIG), "utf8"));
    return { root, cfg, file: (...p) => path.join(root, ...p) };
}

export function save(root, cfg) {
    fs.writeFileSync(path.join(root, CONFIG), JSON.stringify(cfg, null, 2) + "\n");
}

/** A project when there is one, else null (commands that also work outside a project). */
export function maybeLoad(start) {
    return findRoot(start) ? load(start) : null;
}
