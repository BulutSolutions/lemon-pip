"""The voice history on the clock's SD card (Settings, Listen, Voice history: off unless you switch it on), read over USB.

    PORT=/dev/... python3 tools/diary.py list | get [DAY] | wipe | root      (needs pyserial)

get copies what is new into ./diary and checks the length and checksum of every file. It holds words and sound of the people in the room: keep it private."""
import base64, os, sys, time, zlib
from pathlib import Path
import serial
TO = Path("diary"); what = sys.argv[1] if len(sys.argv) > 1 else "list"; day = sys.argv[2] if len(sys.argv) > 2 else ""
s = serial.Serial(); s.port = os.environ.get("PORT") or sys.exit("say PORT=..."); s.baudrate = 115200; s.timeout = .2; s.dtr = s.rts = False; s.open(); buf = b""
def ask(line, wait=30):
    global buf; s.reset_input_buffer(); buf = b""; s.write(f"LOG {line}\n".encode()); quiet = time.time()
    while time.time() - quiet < wait:
        d = s.read(65536)
        if d: buf += d
        *lines, buf = buf.split(b"\n")
        for l in lines:
            p = l.decode(errors="replace").strip().split("\t")
            if p[0] in ("FILE", "B64", "END", "ROOT"): quiet = time.time(); yield p
            if p[0] == "END": return
    sys.exit("the clock does not answer")
def listing():
    f = {}
    for p in ask("LIST"):
        if p[0] == "FILE": f[p[1]] = int(p[2])
        elif p[1] == "-2": sys.exit("no SD card in the clock")
    return dict(sorted(f.items()))
def fetch(name):
    for _ in range(3):
        b = bytearray(); good = True
        for p in ask("GET " + name):
            if p[0] == "B64":
                try: d = base64.b64decode(p[2], validate=True)
                except Exception: good = False; continue
                good &= int(p[1]) == len(b); b += d
            elif p[0] == "END" and good and int(p[1]) == len(b) and int(p[2], 16) == zlib.crc32(b): return bytes(b)
    return None
if what == "root": [print(p[1]) for p in ask("ROOT") if p[0] == "ROOT"]
elif what == "wipe": list(ask("WIPE")); print("left on the card:", len(listing()))
elif what == "list": f = listing(); [print(f"{n:9d}  {k}") for k, n in f.items()]; print(len(f), "files,", sum(f.values()) // 1024, "KB")
elif what == "get":
    t = time.time(); new = bad = 0
    for k, n in listing().items():
        q = TO / k
        if not k.startswith(day) or (q.exists() and q.stat().st_size == n): continue
        b = fetch(k)
        if b is None: bad += 1; print("NOT COPIED", k); continue
        q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(b); new += 1
    print(f"{new} files copied to {TO}, {bad} failed, {time.time() - t:.0f} s")
