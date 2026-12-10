// Sending a file to a machine over a serial adapter (ported from Sharp-PC-G850VS/tools/sendhex.py):
// 8 data bits, no parity, 1 stop bit, RTS/CTS flow control when flow is on, in 64-byte chunks.
// The baud rate and flow come from pocket.json's "serial" (the PC-G850VS: TEXT > SIO, 1200 by default).
import { fail } from "./util.mjs";

export const BAUDS = [300, 600, 1200, 2400, 4800, 9600];

async function serialport() {
    try { return (await import("serialport")).SerialPort; }
    catch { return null; }
}

/** The serial ports, as serialport lists them; null if the serialport module is missing. */
export async function listPorts() {
    const SP = await serialport();
    if (!SP) return null;
    try { return await SP.list(); }
    catch (e) {
        // On Linux serialport runs udevadm, which minimal systems (containers) lack: list the USB serial devices
        if (process.platform === "linux") {
            const fs = await import("node:fs");
            return fs.readdirSync("/dev").filter((f) => /^tty(USB|ACM)\d+$/.test(f)).sort().map((f) => ({ path: "/dev/" + f }));
        }
        fail(`could not list the serial ports: ${e.message}`);
    }
}

/**
 * Send data. linePause (ms): after each line (LF), wait until the line has left at this baud rate,
 * then this long more, for a receiver that is busy at the end of a line (the monitor's R).
 */
export async function send(port, data, { baud = 1200, flow = true, linePause = 0, progress = () => {} } = {}) {
    if (!BAUDS.includes(baud)) fail(`baud must be one of ${BAUDS.join(", ")}`);
    const SP = await serialport();
    if (!SP) fail("the serialport module is not installed (npm install -g serialport, or reinstall @pocketkit/cli): use the manual steps above");
    const sp = new SP({ path: port, baudRate: baud, dataBits: 8, parity: "none", stopBits: 1, rtscts: flow, autoOpen: false });
    await new Promise((res, rej) => sp.open((e) => (e ? rej(new Error(`cannot open ${port}: ${e.message}`)) : res())));
    try {
        let sent = 0;
        const chunks = [];
        if (linePause) for (let i = 0; i < data.length;) {
            const j = data.indexOf(0x0a, i);
            const end = j < 0 ? data.length : j + 1;
            chunks.push([data.subarray(i, end), j >= 0]);
            i = end;
        } else for (let i = 0; i < data.length; i += 64) chunks.push([data.subarray(i, i + 64), false]);
        for (const [chunk, eol] of chunks) {
            const t0 = Date.now();
            await new Promise((res, rej) => sp.write(chunk, (e) => (e ? rej(e) : res())));
            await new Promise((res, rej) => sp.drain((e) => (e ? rej(e) : res())));   // waits while the machine holds CTS off
            if (eol) {   // drain can return while the adapter still holds the bytes: count the time on the wire
                const wire = (chunk.length * 10 * 1000) / baud;
                await new Promise((r) => setTimeout(r, Math.max(0, t0 + wire - Date.now()) + linePause));
            }
            sent += chunk.length;
            progress(sent, data.length);
        }
        await new Promise((r) => setTimeout(r, 200));
    } finally {
        await new Promise((res) => sp.close(() => res()));
    }
}

/**
 * Receive from a machine: the port is opened (8N1, RTS/CTS when flow is on), then bytes are collected
 * until the end-of-file byte (1Ah), or until nothing has come for `idle` ms once something has.
 * waiting(): called once the port is open, to tell the user to start sending.
 */
export async function receive(port, { baud = 1200, flow = true, eof = 0x1a, idle = 3000, waiting = () => {}, progress = () => {} } = {}) {
    if (!BAUDS.includes(baud)) fail(`baud must be one of ${BAUDS.join(", ")}`);
    const SP = await serialport();
    if (!SP) fail("the serialport module is not installed (npm install -g serialport, or reinstall @pocketkit/cli)");
    const sp = new SP({ path: port, baudRate: baud, dataBits: 8, parity: "none", stopBits: 1, rtscts: flow, autoOpen: false });
    await new Promise((res, rej) => sp.open((e) => (e ? rej(new Error(`cannot open ${port}: ${e.message}`)) : res())));
    const parts = [];
    let n = 0;
    try {
        await new Promise((resolve) => {
            let timer = null;
            const done = () => { clearTimeout(timer); sp.removeAllListeners("data"); process.removeListener("SIGINT", done); resolve(); };
            process.once("SIGINT", done);                   // Ctrl-C: keep what came
            sp.on("data", (d) => {
                parts.push(d); n += d.length; progress(n);
                clearTimeout(timer);
                if (d.includes(eof)) return done();
                timer = setTimeout(done, idle);
            });
            waiting();
        });
    } finally {
        await new Promise((res) => sp.close(() => res()));
    }
    return Buffer.concat(parts);
}
