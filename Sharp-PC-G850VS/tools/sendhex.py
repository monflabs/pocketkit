#!/usr/bin/env python3
"""Send a file to a PC-G850V(S) through a serial adapter (macOS / Linux, standard library only).

    python3 tools/sendhex.py /dev/cu.usbserial-XXXX build/ex_hello.hex [--baud 1200] [--noflow]

Start the receiver on the machine first (monitor: R), then run this. The port is set to
the machine's default format: 8 data bits, no parity, 1 stop bit, RTS/CTS flow control
(TEXT > SIO > Format: flow = RS/CS). --baud must match the machine's "baud rate" setting
(default 1200); --noflow turns flow control off (set flow = none on the machine too).
The file is sent as it is (build/NAME.hex from tools/g850build.py already has CR LF line ends),
then the end-of-file byte 1Ah if the file does not end with it: R ends only there. A .hex file is
sent a record at a time, with a 20 ms pause after each line: R stores each record before it reads
the line again (5.7 ms), and a record sent sooner loses its first byte (I/O DEVICE ERROR). Both
were found on a PC-G850VS, with pocket deploy, which sends the same way.
"""
import os, sys, termios, time

LINE_PAUSE = 0.020      # s after each line of a .hex file, once the line is on the wire
EOF = b"\x1a"

BAUDS = {300: termios.B300, 600: termios.B600, 1200: termios.B1200,
         2400: termios.B2400, 4800: termios.B4800, 9600: termios.B9600}


def main():
    args = sys.argv[1:]
    baud, flow = 1200, True
    if "--baud" in args:
        i = args.index("--baud")
        baud = int(args[i + 1])
        del args[i:i + 2]
    if "--noflow" in args:
        args.remove("--noflow")
        flow = False
    if len(args) != 2 or baud not in BAUDS:
        sys.exit(__doc__)
    port, path = args
    data = open(path, "rb").read()
    if not data.endswith(EOF):
        data += EOF
    pace = path.lower().endswith(".hex")

    fd = os.open(port, os.O_RDWR | os.O_NOCTTY)
    try:
        iflag, oflag, cflag, lflag, ispeed, ospeed, cc = termios.tcgetattr(fd)
        iflag = 0                                   # raw: no XON/XOFF, no CR/LF mapping
        oflag = 0
        lflag = 0
        cflag = termios.CS8 | termios.CREAD | termios.CLOCAL
        if flow:
            cflag |= termios.CRTSCTS
        termios.tcsetattr(fd, termios.TCSANOW,
                          [iflag, oflag, cflag, lflag, BAUDS[baud], BAUDS[baud], cc])
        if pace:                                    # a line at a time
            chunks = [line for line in data.splitlines(keepends=True)]
        else:
            chunks = [data[i:i + 64] for i in range(0, len(data), 64)]
        sent = 0
        for chunk in chunks:
            t0 = time.time()
            sent += os.write(fd, chunk)
            termios.tcdrain(fd)                     # waits while the machine holds CTS off
            if pace and chunk.endswith(b"\n"):      # the adapter may still hold bytes: count the wire time
                wire = len(chunk) * 10 / baud
                time.sleep(max(0, t0 + wire - time.time()) + LINE_PAUSE)
            print("\r%d/%d bytes" % (sent, len(data)), end="", flush=True)
        print()
        time.sleep(0.2)
    finally:
        os.close(fd)


if __name__ == "__main__":
    main()
