# PocketPlayground: build and test everything. The work is done by check.py, which also
# runs without make (Windows: py check.py).
#   make check          every test: pkforth on its own Z80 emulator, then the PC-G850VS kit
#   make test           the quick tests of both
#   make check-pkforth / check-kit / clean
PY ?= python3

.PHONY: check test check-pkforth check-kit clean

check:
	$(PY) check.py

test:
	$(PY) check.py --quick

check-pkforth:
	$(PY) check.py pkforth

check-kit:
	$(PY) check.py kit

clean:
	$(PY) check.py clean
