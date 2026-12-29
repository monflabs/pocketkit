#!/usr/bin/env python3
"""Serve _site/ (npm run site) as plain files, for the browser tests: serve.py PORT

python3 -m http.server keeps 5 connections waiting at most, and resets some of those of
four browsers at once ("Failed to fetch").
"""
import functools
import http.server
import pathlib
import sys

SITE = pathlib.Path(__file__).resolve().parent.parent / "_site"


class Server(http.server.ThreadingHTTPServer):
    request_queue_size = 128


handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(SITE))
Server(("127.0.0.1", int(sys.argv[1])), handler).serve_forever()
