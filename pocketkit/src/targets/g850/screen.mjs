// Reading the LCD back as text, with the ROM's own font (ported from tools/runex.py ocr()),
// and as dots (tools/g850test.py art()).
import { loadBanks } from "./rom.mjs";

let font = null;
function getFont() {
    if (!font) {
        const d = loadBanks()[4];
        const base = d[0x3fd4] | (d[0x3fd5] << 8);
        font = new Map();
        for (let c = 0xf8; c > 0x0f; c--) {          // lower codes win on duplicates
            const o = base - 0xc000 + (c - 0x10) * 5;
            font.set(d.subarray(o, o + 5).toString("hex"), c);
        }
    }
    return font;
}

/** 6 rows of 144 VRAM bytes -> 6 strings of 24 characters ("?" unknown, "¤" a graphic glyph). */
export function ocr(rows) {
    const f = getFont();
    return rows.map((row) => {
        let s = "";
        for (let col = 0; col < 24; col++) {
            const g = row.subarray(col * 6, col * 6 + 5);
            let c = f.get(g.toString("hex"));
            if (c === undefined) c = f.get(Buffer.from(g.map((x) => x ^ 0xff)).toString("hex"));   // inverse video
            s += c === undefined ? "?" : c >= 0x20 && c < 0x7f ? String.fromCharCode(c) : "¤";
        }
        return s;
    });
}

export function pixel(rows, x, y) {
    const row = rows[y >> 3];
    return row && x < row.length ? (row[x] >> (y & 7)) & 1 : 0;
}

/** The 144 x 48 LCD as text: '#' dark, '.' clear, with a column ruler. */
export function art(rows) {
    let ruler = "     ";
    for (let x = 0; x < 144; x++) ruler += x % 10 === 0 ? String(Math.floor(x / 10) % 10) : " ";
    const lines = [ruler];
    for (let y = 0; y < 48; y++) {
        let s = String(y).padStart(3) + "  ";
        for (let x = 0; x < 144; x++) s += pixel(rows, x, y) ? "#" : ".";
        lines.push(s);
    }
    return lines.join("\n");
}
