"""English words the repair of misheard words must leave alone: the 40,000 most frequent ones that it would change (word list of GloVe, public domain) -> src/pip_real.h.
python tools/make_real.py glove.txt[.gz]   (one word or vector a line, most frequent first)"""
import gzip, re, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parents[1]; O = R / "src/pip_real.h"; HEAD = "// Made by tools/make_real.py. Do not edit.\n#pragma once\n"
O.write_text(HEAD + 'static const char REAL[] = "";\n'); f = gzip.open(sys.argv[1], "rt", encoding="utf-8") if sys.argv[1].endswith("gz") else open(sys.argv[1], encoding="utf-8")
W = []
for i, l in enumerate(f):
    if i >= 40000: break
    w = l.split(" ", 1)[0]
    if re.fullmatch("[a-z]{4,15}", w): W.append(w)
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "a.c").write_text('#include "%s"\nint main() { char l[64]; static pip_clock_t c; while (scanf("%%63s", l) == 1) if (!known(l) && near(l, &c)) puts(l); }' % (R / "src/pip_heard.c"))
    subprocess.run(["cc", "-w", "-O2", "-include", "stdlib.h", "-DPIP_SAY_TEXT", f"-I{R / 'src'}", f"{d}/a.c", *(str(p) for p in sorted((R / "src").glob("pip_*.c")) if p.name != "pip_heard.c"), "-lm", "-o", f"{d}/a"], check=True)
    out = subprocess.run([f"{d}/a"], input="\n".join(W), capture_output=True, text=True, check=True).stdout.split()
O.write_text(HEAD + 'static const char REAL[] = "' + " ".join(sorted(out)) + '";\n'); print(len(out), "words", O.stat().st_size, "bytes")
