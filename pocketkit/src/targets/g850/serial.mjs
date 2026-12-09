// Sending a file to the machine over a serial adapter (ported from Sharp-PC-G850VS/tools/sendhex.py).
// The machine's default format: 8 data bits, no parity, 1 stop bit, RTS/CTS flow control
// (TEXT > SIO > Format: flow = RS/CS). The baud rate must match the machine's (default 1200).
import { fail } from "../../core/util.mjs";

export const BAUDS = [300, 600, 1200, 2400, 4800, 9600];

async function serialport() {
    try { return (await import("serialport")).SerialPort; }
    catch { return null; }
}

export async function listPorts() {
    const SP = await serialport();
    if (!SP) return null;
    return SP.list();
}

export async function send(port, data, { baud = 1200, flow = true, progress = () => {} } = {}) {
    if (!BAUDS.includes(baud)) fail(`baud must be one of ${BAUDS.join(", ")}`);
    const SP = await serialport();
    if (!SP) fail("the serialport module is not installed (npm install -g serialport, or reinstall @pocketkit/cli): use the manual steps above");
    const sp = new SP({ path: port, baudRate: baud, dataBits: 8, parity: "none", stopBits: 1, rtscts: flow, autoOpen: false });
    await new Promise((res, rej) => sp.open((e) => (e ? rej(new Error(`cannot open ${port}: ${e.message}`)) : res())));
    try {
        let sent = 0;
        for (let i = 0; i < data.length; i += 64) {
            const chunk = data.subarray(i, i + 64);
            await new Promise((res, rej) => sp.write(chunk, (e) => (e ? rej(e) : res())));
            await new Promise((res, rej) => sp.drain((e) => (e ? rej(e) : res())));   // waits while the machine holds CTS off
            sent += chunk.length;
            progress(sent, data.length);
        }
        await new Promise((r) => setTimeout(r, 200));
    } finally {
        await new Promise((res) => sp.close(() => res()));
    }
}
