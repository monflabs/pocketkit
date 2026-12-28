#!/usr/bin/env python3
"""Makes vxload.bas, the BASIC program that receives a .pbf file on Casio's FX-870P and VX-4, from
its machine code in vxload.asm.

    python3 pkforth/tools/mkvxload.py [OUT.bas]
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PKFORTH = os.path.join(HERE, "..", "pkforth" + (".exe" if os.name == "nt" else ""))
AREA = 0x1CD0                                   # where the area for machine code starts
ROOM = 640                                      # for this program's variables, after the area


def text():
    with tempfile.TemporaryDirectory() as d:
        out, lst = os.path.join(d, "vxload.bin"), os.path.join(d, "vxload.lst")
        subprocess.run([PKFORTH, "--target", "hd61700", os.path.join(HERE, "vxload.asm"), "-l", lst, "-o", out], check=True)
        with open(out, "rb") as f:
            code = f.read()
        with open(lst) as f:
            at = {m[2]: int(m[1], 16) for m in re.finditer(r"^([0-9A-F]+) .*?\b(vx_\w+):", f.read(), re.M)}
    start, result, run = at["vx_start"], at["vx_result"], at["vx_run"]
    code = code[:result - start]                # the rest is written by the program
    lines = [
        "10 ' VXLOAD, from pkforth: receives a .pbf file and runs it",
        "20 P=PEEK(&H18A7)+256*PEEK(&H18A8)-%d:H=INT(P/256):L=P-256*H" % ROOM,
        "30 IF PEEK(&H1895)+256*PEEK(&H1896)>=P THEN 50",
        "40 " + "".join("POKE &H%X,%s:" % (0x1895 + i, "LH"[i & 1]) for i in range(6)) + "CLEAR 256",
        "50 CLS:PRINT \"WAIT\":FOR I=%d TO %d:READ A:POKE I,A:NEXT" % (start, start + len(code) - 1),
        "60 CLOSE:OPEN \"COM0:6,N,8,1,N,N,N,N,N\" FOR INPUT AS #1:CLS:PRINT \"SEND THE FILE\"",
        "70 MODE110(%d):CLOSE:CLS:R=PEEK(%d)" % (start, result),
        "80 IF R=0 THEN MODE110(PEEK(%d)+256*PEEK(%d)):END" % (run, run + 1),
        "90 IF R=1 THEN PRINT \"FIRST TYPE CLEAR 256,\";PEEK(%d)+256*PEEK(%d)-%d:PRINT \"THEN RUN\":END"
        % (run + 2, run + 3, AREA - 257 - ROOM),
        "100 IF R=2 THEN PRINT \"ERROR IN THE DATA\"",
        "110 END"]
    for i in range(0, len(code), 24):
        lines.append("%d DATA %s" % (200 + i // 24, ",".join(map(str, code[i:i + 24]))))
    return ("\r\n".join(lines) + "\r\n\x1a").encode("ascii")


if __name__ == "__main__":
    with open(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "vxload.bas"), "wb") as f:
        f.write(text())
