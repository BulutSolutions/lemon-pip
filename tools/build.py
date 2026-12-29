#!/usr/bin/env python3
"""Builds the Lemon Pip firmware. Needs Python 3.9+, a C compiler is not needed.

    python3 tools/build.py            build into build/
    python3 tools/build.py flash PORT build, then write everything to the board
    python3 tools/build.py test       the tests, on this computer (needs cc)

The first build downloads Espressif's compiler and libraries (about 450 MB, checked by SHA-256) into .tools/, or uses the folder in LEMON_TOOLS.
"""
import hashlib, os, platform, shutil, subprocess, sys, tarfile, venv, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
TOOLS = Path(os.environ.get("LEMON_TOOLS", ROOT / ".tools"))
WINDOWS = os.name == "nt"
LIBS = ("https://github.com/espressif/arduino-esp32/releases/download/3.3.5/esp32-3.3.5-libs.tar.xz", "394170d0dbe2c728c8985129275baea61c61d56eb976873ce4cae197a12c0ed0")
GCC_URL = "https://github.com/espressif/crosstool-NG/releases/download/esp-14.2.0_20251107/xtensa-esp-elf-14.2.0_20251107-"
GCC = {
    ("Darwin", "arm64"): ("aarch64-apple-darwin.tar.xz", "cffc8213e8e5fea03d12e027868d743ff4d23263e6d45a98b03d18adec6454de"),
    ("Darwin", "x86_64"): ("x86_64-apple-darwin.tar.xz", "9a0f6f4d83ff39af41f1d2ebbf4683668c95d4a47a3bf5b1fa74eef80f3af1bb"),
    ("Linux", "x86_64"): ("x86_64-linux-gnu.tar.xz", "b0065b3b28d2b5d3bf4868f2fda6bc95d6081025583d1c17b286884bead0305d"),
    ("Windows", "AMD64"): ("x86_64-w64-mingw32.zip", "b0de5062da2f05d1773d1537421134e2a7517bd74a06c3b5763b07f94e38bece"),
}
# where each file goes on the 16 MB flash; the same numbers are in partitions/ and board/main.c
IMAGES = [(0x0, "bootloader.bin"), (0x8000, "partitions.bin"), (0x10000, "firmware.bin"), (0x410000, "ear.bin"), (0x9D0000, "pictures.bin"), (0xCC0000, "voice.bin")]
TEXT = "clock words more now heard natural text text2 bell say".split()


def run(*command, **more):
    subprocess.run([str(c) for c in command], check=True, **more)


def fetch(url, digest, folder):
    done = TOOLS / folder / ".complete"
    if done.exists() and done.read_text() == digest:
        return TOOLS / folder
    TOOLS.mkdir(parents=True, exist_ok=True)
    archive = TOOLS / url.rsplit("/", 1)[1]
    print("Downloading", archive.name, flush=True)
    run("curl", "-fL", "--retry", "3", "-sS", "-o", archive, url)  # curl knows the certificates of the system, python.org's Python does not
    sha = hashlib.sha256()
    with archive.open("rb") as f:
        while block := f.read(1 << 20):
            sha.update(block)
    if sha.hexdigest() != digest:
        archive.unlink()
        sys.exit(f"{archive.name}: wrong checksum, nothing was used")
    target = TOOLS / folder
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir()
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            z.extractall(target)
    else:
        with tarfile.open(archive) as t:
            t.extractall(target, **({"filter": "tar"} if hasattr(tarfile, "tar_filter") else {}))
    archive.unlink()
    done.write_text(digest)
    return target


def esptool():
    place = TOOLS / "python"
    python = place / ("Scripts/python.exe" if WINDOWS else "bin/python")
    if not python.exists():
        venv.create(place, with_pip=True)
        run(python, "-m", "pip", "-q", "install", "esptool==5.1.0", "esp-idf-nvs-partition-gen==0.2.0")
    return python


def partitions():
    """The binary table that belongs to partitions/lemon_pip_16MB.csv."""
    import struct
    kinds = {"app": 0, "data": 1}
    subs = {"factory": 0, "nvs": 2}
    table = b""
    for line in (ROOT / "partitions/lemon_pip_16MB.csv").read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            name, kind, sub, at, size = [x.strip() for x in line.split(",")]
            table += struct.pack("<HBBII16sI", 0x50AA, kinds[kind], subs[sub] if sub in subs else int(sub, 0), int(at, 0), int(size, 0), name.encode(), 0)
    table += b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(table).digest()
    return table.ljust(0xC00, b"\xff")


def build():
    libs = fetch(*LIBS, "libs")
    sdk = next(libs.glob("**/esp32s3/flags")).parent
    system = (platform.system(), platform.machine())
    if system not in GCC:
        sys.exit(f"No compiler for {system}. Use macOS, Linux x86_64 or Windows x86_64.")
    name, digest = GCC[system]
    tail = ".exe" if WINDOWS else ""
    gcc = next(fetch(GCC_URL + name, digest, "gcc").glob("**/bin/xtensa-esp32s3-elf-gcc" + tail))
    gxx = gcc.with_name("xtensa-esp32s3-elf-g++" + tail)
    python = esptool()
    shutil.rmtree(BUILD, ignore_errors=True)
    (BUILD / "obj").mkdir(parents=True)

    sources = sorted((ROOT / "src").glob("*.c")) + [ROOT / "board/main.c"] + sorted((ROOT / "lib").glob("*/*.c"))
    here = [ROOT / "board", ROOT / "src", ROOT / "lib/tinyasr", ROOT / "lib/tinyasr/include", ROOT / "lib/es7210", ROOT / "lib/es8311"]
    size = {"MODEL_SIZE": ROOT / "models/ear.tnm", "LEMON_SIZE": ROOT / "assets/lemon.bin", "VOICE_SIZE": ROOT / "assets/voice.bin"}
    q = lambda p: '"' + str(p).replace("\\", "/") + '"'
    flags = BUILD / "compile.txt"
    flags.write_text("\n".join([f"@{q(sdk / 'flags/c_flags')}", "-O2 -ffp-contract=off -w", *(f"-D{k}={v.stat().st_size}" for k, v in size.items()), *(f"-I{q(h)}" for h in here),
                                f"-iprefix {q(str(sdk / 'include') + '/')}", f"@{q(sdk / 'flags/includes')}", f"@{q(sdk / 'flags/defines')}", f"-I{q(sdk / 'qio_opi/include')}",
                                f"-ffile-prefix-map={q(ROOT)}=.", f"-ffile-prefix-map={q(sdk)}=sdk"]))

    def compile_one(source):
        out = BUILD / "obj" / (source.stem + ".o")
        run(gcc, f"@{flags}", "-c", source, "-o", out)
        return out

    with ThreadPoolExecutor(int(os.environ.get("JOBS", min(4, os.cpu_count() or 1)))) as pool:
        objects = list(pool.map(compile_one, sources))
    elf = BUILD / "firmware.elf"
    run(gxx, f"@{ROOT / 'tools/link_flags.txt'}", *(f"-L{sdk / d}" for d in ("qio_opi", "ld", "lib")), f"@{sdk / 'flags/ld_scripts'}", "-o", elf, *objects,
        "-Wl,--start-group", f"@{sdk / 'flags/ld_libs'}", "-Wl,--end-group", stdout=subprocess.DEVNULL)
    image = [python, "-m", "esptool", "--chip", "esp32s3", "elf2image", "--flash-mode", "dio", "--flash-size", "16MB", "--flash-freq", "80m"]
    run(*image, "--elf-sha256-offset", "0xb0", "-o", BUILD / "firmware.bin", elf, stdout=subprocess.DEVNULL)
    run(*image, "-o", BUILD / "bootloader.bin", next(sdk.glob("bin/bootloader_qio_80m.elf")), stdout=subprocess.DEVNULL)
    (BUILD / "partitions.bin").write_bytes(partitions())
    for source, name in ((size["MODEL_SIZE"], "ear.bin"), (size["LEMON_SIZE"], "pictures.bin"), (size["VOICE_SIZE"], "voice.bin")):
        shutil.copyfile(source, BUILD / name)
    ends = [at for at, _ in IMAGES[1:]] + [1 << 24]
    for (at, name), end in zip(IMAGES, ends):
        length = (BUILD / name).stat().st_size
        assert length and at + length <= end, f"{name} does not fit"
        print(f"0x{at:06x}  {length:>9,} bytes  {name}")


def flash(port):
    run(esptool(), "-m", "esptool", "--chip", "esp32s3", "--port", port, "--baud", "921600", "write-flash", *(x for at, name in IMAGES for x in (hex(at), BUILD / name)))


def test():
    out = ROOT / "build/test"
    out.mkdir(parents=True, exist_ok=True)
    code = [ROOT / f"src/pip_{x}.c" for x in ("ui", "set", *TEXT)]
    feed = {"natural": "natural.txt", "say": "say.txt", "talk": "talk.txt", "state": "state.txt"}
    more = {"say": [ROOT / "assets/voice.bin"], "draw": [ROOT / "assets/lemon.bin"]}
    bad = 0
    for name in "set clock words natural say draw fit talk state seg".split():
        run(os.environ.get("CC", "cc"), "-w", "-O2", "-include", "stdlib.h", "-DPIP_SAY_TEXT", f"-I{ROOT / 'src'}", *(c for c in code if name != "fit" or c.name != "pip_ui.c"), ROOT / f"test/test_{name}.c", *([f"-I{ROOT / 'lib/tinyasr/include'}", ROOT / "lib/tinyasr/tasr_seg.c"] if name == "seg" else []), "-lm", "-o", out / name)
        text = (ROOT / "test" / feed[name]).read_bytes() if name in feed else None
        last = subprocess.run([str(out / name), *map(str, more.get(name, []))], input=text, capture_output=True, cwd=ROOT)
        lines = last.stdout.decode(errors="replace").strip().splitlines()
        summary = lines[-1] if lines else "no answer"
        good = last.returncode == 0 and (name == "talk" or " 0 wrong" in " " + summary)
        bad += not good
        print("ok   " if good else "WRONG", name, "|", summary)
    sys.exit(bool(bad))


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "build"
    if what == "test":
        test()
    elif what in ("build", "flash"):
        build()
        if what == "flash":
            flash(sys.argv[2])
    else:
        sys.exit(__doc__)
