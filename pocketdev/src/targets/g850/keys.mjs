// Text -> PC-G850V(S) key codes, from the ROM's KEY2ASC table at 8AC5h, 6 bytes per key code:
// the CAPS or plain column first, else the SHIFT column (code + 80h). Port of research/tools/keys.py.
import { loadBanks } from "./rom.mjs";
import { fail, hex2 } from "../../core/util.mjs";

const TABLE = 0x8ac5;

export function keymap() {
    const b0 = loadBanks()[0];
    const ent = (k) => b0.subarray(TABLE - 0x8000 + 6 * k, TABLE - 0x8000 + 6 * k + 6);
    const m = new Map();
    for (let k = 1; k < 0x53; k++) {
        const e = ent(k);
        for (const c of [e[4], e[0]]) if (c && c < 0x80 && !m.has(c)) m.set(c, k);
    }
    for (let k = 1; k < 0x53; k++) {
        const c = ent(k)[2];
        if (c && c < 0x80 && !m.has(c)) m.set(c, k | 0x80);
    }
    return m;
}

export function keys(text) {
    const m = keymap();
    return [...text].map((ch) => {
        const k = m.get(ch.charCodeAt(0));
        if (k === undefined) fail(`no key types ${JSON.stringify(ch)}`);
        return hex2(k);
    }).join(" ");
}
