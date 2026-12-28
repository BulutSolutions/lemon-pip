"""The spoken answers: short pieces in one voice (Kokoro-82M, Apache 2.0, voice af_heart) -> assets/voice.bin and src/pip_voice.h. pip_say.c puts them together.
"SAY1", number of pieces; per piece where it starts, samples; then IMA ADPCM, 16 kHz, 4 bits a sample, low half first, each piece from predictor 0 and step 0.
python make_voice.py   (needs kokoro, torch 2.8, scipy, soundfile; keeps the pieces in $PIECES and makes only what is missing)"""
import os, re, struct, sys, warnings; warnings.filterwarnings("ignore")
import numpy as np, soundfile as sf
from pathlib import Path
A = Path(__file__).resolve().parents[2]; P = Path(os.environ["PIECES"]); P.mkdir(parents=True, exist_ok=True)
ONE = "zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split(); TEN = "x x twenty thirty forty fifty".split()
num = lambda n: ONE[n] if n < 20 else TEN[n // 10] + (" " + ONE[n % 10] if n % 10 else "")
READY = ["egg", "pasta", "pizza", "tea", "rice", "coffee", "bread", "cake", "chicken", "soup", "steak", "laundry"]
PHRASE = dict(NOW="Starting now.", OKAY="Okay,", MORE="more.", LESS="less.", LEFT="left.", PAUSED="Paused.", GO="Okay, going on.", GONE="Timer cancelled.", CLEAR="All cleared.", ITS="It's", ALARM="Alarm set for", ALARM_OFF="Alarm off.", ALARM_AT="Your alarm is set for", SNOOZE="Okay, a little longer.", WATCH="Stopwatch started.", WATCH_GONE="Stopwatch closed.", WATCH_STOP="Stopped.", WATCH_ZERO="Back to zero.", LAP="Lap.", SO_FAR="so far.", FOCUS="Let's focus.", BREAK="Time for a break.", WORK="Back to work.", ROUNDS="That was the last round. Well done!", POMO_OFF="Pomodoro stopped.", UP="Time's up!", MORNING="Good morning!", AGAIN="Sorry, could you say that again?", NO_TIMER="No timer is running.", NO_NAME="I don't have a timer with that name.", NO_ALARM="No alarm is set.", NO_TIME="I don't know the time yet.", NO_WATCH="The stopwatch is not running.", NO_POMO="No pomodoro is running.", HOW_LONG="For how long?", WHEN="For what time?", FULL="Four timers are running already.", OVER="That time is over for today.",
    HELP="Just talk to me. Say: ten minute pasta timer. Wake me up at six forty. How long is left? Or, start a pomodoro.", REMIND_IN="I'll remind you in", REMIND_AT="I'll remind you at", REMIND="Here is your reminder.", ENDS="It ends at", OR_EVE="Or in the evening?", OR_MORN="Or in the morning?", WEEKDAYS="on weekdays.", EVERYDAY="every day.", TOMORROW="tomorrow.", OCLOCK="o'clock.", AM="A M.", PM="P M.", CANNOT="Sorry, I can't do that. I only keep time.")
pieces = [(f"M{n}", num(n) + (" minute," if n == 1 else " minutes,")) for n in range(1, 60)] + [(f"S{n}", num(n) + (" second," if n == 1 else " seconds,")) for n in range(1, 60)] + [(f"H{n}", num(n) + (" hour," if n == 1 else " hours,")) for n in range(1, 25)] + [(f"T{n}", num(n) + ",") for n in range(1, 13)] + [(f"U{n}", ("oh " if n < 10 else "") + num(n) + ",") for n in range(1, 60)] + [("R_" + w.upper(), f"Your {w} is ready.") for w in READY] + list(PHRASE.items()) + [(f"D{i + 1}", d + ",") for i, d in enumerate("Sunday Monday Tuesday Wednesday Thursday Friday Saturday".split())] + [(f"MO{i + 1}", m) for i, m in enumerate("January February March April May June July August September October November December".split())] + [(f"O{i + 1}", o + ".") for i, o in enumerate("first second third fourth fifth sixth seventh eighth ninth tenth eleventh twelfth thirteenth fourteenth fifteenth sixteenth seventeenth eighteenth nineteenth twentieth twenty-first twenty-second twenty-third twenty-fourth twenty-fifth twenty-sixth twenty-seventh twenty-eighth twenty-ninth thirtieth thirty-first".split())]
if any(not (P / f"{k}.wav").exists() for k, _ in pieces):
    import torch; from kokoro import KPipeline; from scipy.signal import resample_poly; torch.set_num_threads(2); pipe = KPipeline(lang_code="a", repo_id="hexgrad/Kokoro-82M", device="cpu")
    for k, t in pieces:
        if (P / f"{k}.wav").exists(): continue
        a = np.concatenate([np.asarray(r.audio) for r in pipe(t, voice="af_heart", speed=1.0)]); a = resample_poly(a, 2, 3); e = np.sqrt(np.convolve(a ** 2, np.ones(160) / 160, "same")); on = np.where(e > .012)[0]; a = a[max(0, on[0] - 480):on[-1] + 960]
        n = 160; a[:n] *= np.linspace(0, 1, n); a[-480:] *= np.linspace(1, 0, 480); v = np.sqrt(np.sort(a ** 2)[len(a) // 3:].mean()); a *= min(.11 / v, .92 / np.abs(a).max()); sf.write(P / f"{k}.wav", a, 16000)
STEP = [int(x) for x in "7 8 9 10 11 12 13 14 16 17 19 21 23 25 28 31 34 37 41 45 50 55 60 66 73 80 88 97 107 118 130 143 157 173 190 209 230 253 279 307 337 371 408 449 494 544 598 658 724 796 876 963 1060 1166 1282 1411 1552 1707 1878 2066 2272 2499 2749 3024 3327 3660 4026 4428 4871 5358 5894 6484 7132 7845 8630 9493 10442 11487 12635 13899 15289 16818 18500 20350 22385 24623 27086 29794 32767".split()]; MOVE = [-1, -1, -1, -1, 2, 4, 6, 8]
def pack(x):
    p = i = 0; o = bytearray(); half = None
    for s in x.tolist():
        st = STEP[i]; d = s - p; c = 8 if d < 0 else 0; d = abs(d); q = st >> 3
        for bit, h in ((4, st), (2, st >> 1), (1, st >> 2)):
            if d >= h: c |= bit; d -= h; q += h
        p = max(-32768, min(32767, p - q if c & 8 else p + q)); i = max(0, min(88, i + MOVE[c & 7]))
        if half is None: half = c
        else: o.append(half | c << 4); half = None
    if half is not None: o.append(half)
    return bytes(o)
body = bytearray(); head = []
for k, _ in pieces: x = (np.asarray(sf.read(P / f"{k}.wav")[0]) * 32767).astype(int); head.append((8 + 8 * len(pieces) + len(body), len(x))); body += pack(x)
out = b"SAY1" + struct.pack("<I", len(pieces)) + b"".join(struct.pack("<2I", *h) for h in head) + bytes(body); (A / "assets/voice.bin").write_bytes(out)
esc = lambda t: t.replace('"', '\\"')
(A / "src/pip_voice.h").write_text("// Made by tools/voice/make_voice.py. Do not edit.\n#pragma once\nenum { " + ", ".join("SAY_" + k for k, _ in pieces) + ", SAY_PIECES };\n#ifdef PIP_SAY_TEXT  // for tests and the emulator\nstatic const char *const SAY_TEXT[] = {" + ", ".join(f'"{esc(t)}"' for _, t in pieces) + "};\n#endif\n")
print(len(pieces), "pieces", round(sum(h[1] for h in head) / 16000), "s", round(len(out) / 1e6, 2), "MB")
