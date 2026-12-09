// Transfer formats for the monitor: Intel HEX (R command) and the S/E type-in listing.
// Ported from Sharp-PC-G850VS/tools/g850build.py; the output is byte for byte the same.
import { hex2, hex4 } from "./util.mjs";

export function ihex(data, org, reclen = 16) {
    const lines = [];
    for (let off = 0; off < data.length; off += reclen) {
        const chunk = data.subarray(off, off + reclen);
        const addr = org + off;
        const rec = [chunk.length, addr >> 8, addr & 0xff, 0, ...chunk];
        const sum = (-rec.reduce((a, b) => a + b, 0)) & 0xff;
        lines.push(":" + rec.map(hex2).join("") + hex2(sum));
    }
    lines.push(":00000001FF");
    return lines.join("\r\n") + "\r\n";
}

export function typein(data, org) {
    const out = [];
    for (let blk = 0; blk < data.length; blk += 16) {
        const a = org + blk;
        const part = data.subarray(blk, blk + 16);
        out.push(`${hex4(a)}: ${[...part.subarray(0, 8)].map(hex2).join(" ")}`);
        if (part.length > 8) out.push(`${hex4(a + 8)}: ${[...part.subarray(8)].map(hex2).join(" ")}`);
        // The monitor's D command shows the sum of the whole 16-byte block at (a & FFF0h);
        // it matches this value when the block is fully covered by the program.
        const note = part.length === 16 ? "" : ` (these ${part.length} bytes only; D adds the rest of the block)`;
        out.push(`      D${hex4(a)} checksum ${hex2(part.reduce((s, b) => s + b, 0) & 0xff)}${note}`);
    }
    return out.join("\n") + "\n";
}

/** Parse Intel HEX into { addr: byte } records (for tests). */
export function parseIhex(text) {
    const mem = new Map();
    for (const line of text.split(/\r?\n/)) {
        if (!line.startsWith(":")) continue;
        const b = Buffer.from(line.slice(1), "hex");
        if (b[3] !== 0) continue;
        const addr = (b[1] << 8) | b[2];
        for (let i = 0; i < b[0]; i++) mem.set(addr + i, b[4 + i]);
    }
    return mem;
}
