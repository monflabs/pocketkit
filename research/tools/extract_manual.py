#!/usr/bin/env python3
"""Extract the text of PC-G850VSEng_V3_0.pdf (needs `pip install pypdf`).
Usage: extract_manual.py research/PC-G850VSEng_V3_0.pdf > manual.txt
Get the PDF first: see research/README.md."""
import sys
import pypdf

r = pypdf.PdfReader(sys.argv[1])
for i, p in enumerate(r.pages):
    print(f"\n=====PAGE {i+1}=====")
    print(p.extract_text() or "")
