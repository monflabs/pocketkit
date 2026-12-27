#!/usr/bin/env python3
"""Check INCLUDE: where it finds a file, and the URLs it reads.

    python3 pkforth/tests/include.py

Builds a tree of small files in a temporary folder and compiles programs that include them with
--run, from another folder than theirs: names relative to the including file (nested, in a
sub-folder, with ..), absolute paths, file:// URLs, the -I folders, a name without an extension
(then .fs), and the errors (not found, an .asm file, a file that includes itself, a protocol
not supported). http:// is checked with a server of this script on 127.0.0.1, through curl;
that part is skipped, saying so, if curl is missing or cannot reach the server.
"""
import functools, http.server, os, shutil, socketserver, subprocess, sys, tempfile, threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

FILES = {
    "prog/sub/a.fs": ": A 1 ;\nINCLUDE b\n",             # b: sub/b.fs, next to a.fs
    "prog/sub/b.fs": ": B 2 ;\nINCLUDE ../c.fs\n",
    "prog/c.fs": ": C 3 ;\n",
    "other/d.fs": ": D 4 ;\n",
    "other/e f.fs": ": E 5 ;\n",
    "lib/l.fs": ": L 6 ;\n",
    "prog/self.fs": "INCLUDE self\n",
    "prog/bad.fs": ": OK 1 ;\n: BAD 1 2 + FOO ;\n",
    "prog/x.asm": "        nop\n",
}


def pkforth(top, src, *opts, env=None):
    path = os.path.join(top, "prog", "t.fs")
    with open(path, "w") as f:
        f.write(src)
    r = subprocess.run([machine.PKFORTH, "--run", *opts, path], capture_output=True, text=True, cwd="/" if os.name != "nt" else None, env=env)
    return r.returncode, r.stdout.strip(), r.stderr.strip()


def check(bad, what, got, want):
    rc, out, err = got
    ok = (rc == 0 and out == want) if not want.startswith("error:") else (rc != 0 and want[6:] in err)
    if not ok:
        bad.append("%s: expected %r, got rc %d, %r %r" % (what, want, rc, out, err))


def main():
    machine.build.ensure_pkforth()
    top = tempfile.mkdtemp(prefix="pkforth-include-")
    bad = []
    try:
        for name, text in FILES.items():
            os.makedirs(os.path.dirname(os.path.join(top, name)), exist_ok=True)
            with open(os.path.join(top, name), "w") as f:
                f.write(text)
        t = top.replace(os.sep, "/")
        url = "file://" + ("" if t.startswith("/") else "/") + t
        check(bad, "relative, nested, absolute, file://, -I", pkforth(top,
              "INCLUDE sub/a\nINCLUDE %s/other/d.fs\nINCLUDE %s/other/e%%20f.fs\nINCLUDE l\n"
              ": MAIN A . B . C . D . E . L . ;\n" % (t, url), "-I", os.path.join(top, "lib")), "1 2 3 4 5 6")
        check(bad, "not found", pkforth(top, "INCLUDE nothere\n"), "error:INCLUDE nothere: not found")
        check(bad, "the -I folders are not searched for an absolute name",
              pkforth(top, "INCLUDE /nothere/l.fs\n", "-I", os.path.join(top, "lib")), "error:not found")
        check(bad, "assembly", pkforth(top, "INCLUDE x.asm\n"), "error:INCLUDE takes Forth source")
        check(bad, "itself", pkforth(top, "INCLUDE self\n"), "error:does a file include itself?")
        check(bad, "protocol", pkforth(top, "INCLUDE ftp://h/x.fs\n"), "error:this protocol is not supported")
        check(bad, "relative file://", pkforth(top, "INCLUDE file://x.fs\n"), "error:file:///path")
        check(bad, "a folder", pkforth(top, "INCLUDE sub\n"), "error:not found")
        check(bad, "an error in an included file", pkforth(top, "INCLUDE bad\n"), "error:bad.fs:2:13: error: undefined word FOO")
        env = dict(os.environ, PATH=os.path.join(top, "no-such-folder"))
        if "ASAN_OPTIONS" in env:       # under tests/sanitize.py: no symbolizer on that PATH
            env["ASAN_OPTIONS"] += ":symbolize=0"
        check(bad, "no curl", pkforth(top, "INCLUDE http://127.0.0.1:1/x.fs\n", env=env), "error:needs the curl command")
        note = http_checks(top, bad)
    finally:
        shutil.rmtree(top, ignore_errors=True)
    for b in bad:
        print("FAIL  " + b)
    print(("ok    " if not bad else "FAIL  ") + "INCLUDE: files, file:// URLs, -I folders and errors%s" % note)
    return 1 if bad else 0


def http_checks(top, bad):
    if not shutil.which("curl"):
        return "; http:// skipped: no curl command"
    handler = functools.partial(Quiet, directory=top)
    srv = Server(("127.0.0.1", 0), handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = "http://127.0.0.1:%d" % srv.server_address[1]
    try:
        probe = subprocess.run(["curl", "-fs", "--max-time", "10", "-o", os.devnull, base + "/prog/c.fs"])
        if probe.returncode:
            return "; http:// skipped: curl cannot reach a server on 127.0.0.1 here (exit %d)" % probe.returncode
        check(bad, "http://, nested relative to the URL", pkforth(top,
              "INCLUDE %s/prog/sub/a\nINCLUDE HTTP://127.0.0.1:%d/other/e%%20f.fs\n: MAIN A . B . C . E . ;\n"
              % (base, srv.server_address[1])), "1 2 3 5")
        check(bad, "http:// not found", pkforth(top, "INCLUDE %s/nothere\n" % base), "error:nothere.fs)")
        check(bad, "an error in a URL's file", pkforth(top, "INCLUDE %s/prog/bad\n" % base),
              "error:%s/prog/bad.fs:2:13: error: undefined word FOO" % base)
        return ", http://"
    finally:
        srv.shutdown()


class Server(socketserver.ThreadingTCPServer):
    """not http.server's HTTPServer, which looks its host's name up: seconds, without DNS"""
    daemon_threads = True


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


if __name__ == "__main__":
    sys.exit(main())
