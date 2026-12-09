import * as g850 from "./g850/index.mjs";
import { fail } from "../core/util.mjs";

export const TARGETS = { g850 };

export function target(name) {
    const t = TARGETS[String(name || "").toLowerCase()];
    if (!t) fail(`unknown target ${name}: one of ${Object.keys(TARGETS).join(", ")}`);
    return t;
}
