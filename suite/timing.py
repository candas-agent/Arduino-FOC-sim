#!/usr/bin/env python3
"""How long the calculations of the library take on a processor, without a board (docs/timing.md): the program
sketches/timing is compiled as for a board, with the compiler of the STM32 Arduino core, and runs in an emulator that
counts the cycles (suite/cortexm.py). Two versions are compared: the same program gives the same number, to the cycle.

    python3 suite/timing.py                              # simplefoc/Arduino-FOC@dev
    python3 suite/timing.py --lib pull/123               # a pull request, compared with dev
    python3 suite/timing.py --lib ../Arduino-FOC --against dev
Report: out/timing/report.md, out/timing/results.json. Exit code: 0, or 2 when nothing could be measured (it does not compile...).
"""
import argparse
import hashlib
import json
import os
import platform
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import library  # noqa: E402

ROOT = build.ROOT
BOARD = os.path.join(ROOT, "sim", "timing")
SKETCH = os.path.join(ROOT, "sketches", "timing", "timing.ino")
# the compiler that the STM32 Arduino core 2.7.1 installs
GCC = "12.2.1-1.2"
GCC_URL = "https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v%s/xpack-arm-none-eabi-gcc-%s-linux-%s.tar.gz"
GCC_SHA256 = {"x64": "65b52009ff1b7f22f5e030cc04e17e5e7d7f2436a62488aca905062a71d3944c",
              "arm64": "dbf5e36b20f236ead98c6c24daaeafb5ed8b9a7be76895f5e0c7b79cb2b90073"}
# clock [MHz]; flash: cycles of wait, lines of 32 bytes kept from the code and from the constants
PROCESSORS = {
    "f103": {"title": "F103", "about": "Cortex-M3 without FPU, 64 MHz, as a GD32F103", "cpu": "cortex-m3", "mhz": 64, "flash": None, "options": [], "small": 1},
    "g431": {"title": "G431", "about": "Cortex-M4 with FPU, 170 MHz, as an STM32G431", "cpu": "cortex-m4", "mhz": 170,
             "flash": {"wait": 8, "code": 32, "data": 8}, "options": ["-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"], "small": 4}}
# "small" [%]: a smaller change is not counted. The files of dev linked in another order take the same time on the F103, and up
# to 4 % more or less on the G431: other parts of the program are then in the cache of its flash
SMALL_US = 0.1  # nor one of less than this [us]
ROW = struct.Struct("<III")


class NotMeasured(Exception):
    """The reason, on one line."""


def compiler():
    """The path of arm-none-eabi-g++, downloaded the first time (230 MB)."""
    if os.environ.get("ARM_NONE_CXX"):
        return os.environ["ARM_NONE_CXX"]
    dest = os.path.join(ROOT, ".cache", "arm-none-eabi-gcc-" + GCC)
    cxx = os.path.join(dest, "bin", "arm-none-eabi-g++")
    if os.path.exists(cxx):
        return cxx
    machine = {"x86_64": "x64", "aarch64": "arm64"}.get(platform.machine())
    if platform.system() != "Linux" or not machine:
        raise NotMeasured("no compiler for this computer: give arm-none-eabi-g++ in ARM_NONE_CXX")
    part = "%s.%d.part" % (dest, os.getpid())
    os.makedirs(part)
    try:
        archive = os.path.join(part, "gcc.tar.gz")
        with urllib.request.urlopen(GCC_URL % (GCC, GCC, machine), timeout=120) as r, open(archive, "wb") as f:
            shutil.copyfileobj(r, f)
        with open(archive, "rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != GCC_SHA256[machine]:
                raise NotMeasured("the compiler downloaded is not the one expected")
        with tarfile.open(archive) as t:
            t.extractall(part, filter="tar")
        os.remove(archive)
        if not os.path.isdir(dest):
            os.rename(os.path.join(part, "xpack-arm-none-eabi-gcc-" + GCC), dest)
    except OSError as e:
        raise NotMeasured("the compiler could not be downloaded: %s" % e) from e
    finally:
        shutil.rmtree(part, ignore_errors=True)
    return cxx


def compile_program(lib, processor, out, jobs):
    """Compiles the library and the sketch to the file out, in a folder of its own, with the options of the STM32 Arduino core. Returns the bytes of the program in flash."""
    x, cxx = PROCESSORS[processor], compiler()
    target = ["-mcpu=" + x["cpu"], "-mthumb"] + x["options"]
    flags = target + build.CORE_OPTIONS + ["-ffunction-sections", "-fdata-sections", "-DARDUINO=10819", "-w", "-I", BOARD, "-I", os.path.join(lib, "src"), "-include", "Arduino.h"]
    objs = os.path.dirname(out)

    def one(k_src):
        k, src = k_src
        obj = os.path.join(objs, "%d.o" % k)
        r = subprocess.run([cxx] + flags + ["-x", "c++", "-c", src, "-o", obj], capture_output=True, text=True)
        if r.returncode:
            raise NotMeasured(build.build_error(r.stderr, lib)["line"])
        return obj
    with ThreadPoolExecutor(jobs) as ex:
        files = list(ex.map(one, enumerate(build.library_sources(lib) + [os.path.join(BOARD, "board.cpp"), SKETCH])))
    r = subprocess.run([cxx] + target + ["--specs=nano.specs", "--specs=nosys.specs", "-nostartfiles", "-T", os.path.join(BOARD, "link.ld"),
                                         "-Wl,--gc-sections", "-o", out] + files, capture_output=True, text=True)
    if r.returncode:
        raise NotMeasured(build.build_error(r.stderr, lib)["line"])
    r = subprocess.run([cxx.replace("g++", "size"), out], capture_output=True, text=True, check=True)
    text, data = r.stdout.splitlines()[1].split()[:2]
    return int(text) + int(data)


def play(elf, processor):
    """{name of the case: [mean, longest] in cycles}"""
    try:
        import cortexm
    except ImportError as e:
        raise NotMeasured("%s: pip install -r requirements-timing.txt" % e) from e
    x = PROCESSORS[processor]
    m = cortexm.Machine(elf, x["cpu"], x["mhz"], x["flash"])
    try:
        m.run()
    except RuntimeError as e:
        raise NotMeasured(str(e)) from e
    n, = struct.unpack("<I", m.read("timing_count"))
    rows, out = m.read("timing_rows"), {}
    for k in range(n):
        name, mean, longest = ROW.unpack_from(rows, k * ROW.size)
        out[m.text(name)] = [mean / 100, longest]
    return out


def measure(lib, out, jobs=os.cpu_count() or 1):
    """{processor: {"size": bytes, "cycles": {case: [mean, longest]}}}. out: folder of the programs. The same program is played once."""
    os.makedirs(out, exist_ok=True)
    res = {}
    for p in PROCESSORS:
        with tempfile.TemporaryDirectory(dir=out) as tmp:
            elf = os.path.join(tmp, "timing.elf")
            size = compile_program(lib, p, elf, jobs)
            with open(elf, "rb") as f, open(os.path.join(ROOT, "suite", "cortexm.py"), "rb") as g:
                kept = os.path.join(out, "%s-%s.json" % (p, hashlib.sha1(f.read() + g.read() + repr(PROCESSORS[p]).encode()).hexdigest()[:16]))
            if not os.path.exists(kept):
                cycles = play(elf, p)
                with open(kept, "w") as f:
                    json.dump(cycles, f)
            with open(kept) as f:
                res[p] = {"size": size, "cycles": json.load(f)}
    return res


# ------------------------------------------------------------------------------------------------ comparison
def changes(new, old):
    """[(processor, case, change in %, old, new)] of the mean time of the cases both have."""
    return [(p, c, 100 * (new[p]["cycles"][c][0] / old[p]["cycles"][c][0] - 1), old[p]["cycles"][c][0], new[p]["cycles"][c][0])
            for p in PROCESSORS for c in old[p]["cycles"] if c in new[p]["cycles"]]


def us(cycles, processor):
    return cycles / PROCESSORS[processor]["mhz"]


def counts(processor, change, old, new):
    """This change is more than the way the program is laid out in the flash."""
    return abs(change) >= PROCESSORS[processor]["small"] and abs(us(new - old, processor)) >= SMALL_US


def verdict(new, old):
    """What changed in time: {"word": "slower", "faster", "mixed" or "same", "most": {"up", "down": largest changes in %, 0 if none},
    "text": where they are}."""
    x = [c for c in changes(new, old) if counts(c[0], *c[2:])]
    up, down = max(x, key=lambda c: c[2], default=None), min(x, key=lambda c: c[2], default=None)
    up, down = up if up and up[2] > 0 else None, down if down and down[2] < 0 else None
    return {"word": "mixed" if up and down else "slower" if up else "faster" if down else "same",
            "most": {"up": round(up[2], 1) if up else 0, "down": round(down[2], 1) if down else 0},
            "text": ", ".join("%+.0f %% (%s, %s)" % (c[2], c[1], PROCESSORS[c[0]]["title"]) for c in (up, down) if c)}


SAY = {"same": "same time", "mixed": "slower and faster", "slower": "slower", "faster": "faster"}


def in_short(v):
    """A verdict in one line."""
    return SAY[v["word"]] + (", %s%s" % ("" if v["word"] == "mixed" else "up to ", v["text"]) if v["text"] else "")


def table(new, old=None):
    """The lines of a table: one row for each case, the time on each processor and its change."""
    L = ["| Calculation | %s |" % " | ".join("%s [µs] | change" % x["title"] if old else "%s [µs]" % x["title"] for x in PROCESSORS.values()),
         "|---|" + "---:|" * (len(PROCESSORS) * (2 if old else 1))]
    for c in new["f103"]["cycles"]:
        cells = []
        for p in PROCESSORS:
            n = new[p]["cycles"][c][0]
            o = old[p]["cycles"].get(c) if old else None
            cells.append("%.1f" % us(n, p))
            if old:
                d = 100 * (n / o[0] - 1) if o else None
                cells.append("new" if d is None else "=" if abs(d) < 0.05 else "**%+.1f %%**" % d if counts(p, d, o[0], n) else "%+.1f %%" % d)
        L.append("| %s | %s |" % (c, " | ".join(cells)))
    size = []
    for p in PROCESSORS:
        size.append("%d" % new[p]["size"])
        if old:
            size.append("%+d" % (new[p]["size"] - old[p]["size"]))
    return L + ["| *size of this program [bytes]* | %s |" % " | ".join(size)]


def note():
    return "Mean of 64 loops at 50 rad/s, both ways. %s. The registers of the processor (PWM, ADC, bus of a sensor) are not counted." % (
        "; ".join("%s: %s" % (x["title"], x["about"]) for x in PROCESSORS.values()))


def measure_all(libs, out):
    """measure() for each folder of libs, on every core: the result, or why there is none (text)."""
    compiler()  # downloaded once
    with ProcessPoolExecutor() as ex:
        return list(ex.map(_measure_one, [(lib, out) for lib in libs]))


def _measure_one(a):
    try:
        return measure(*a, jobs=1)
    except NotMeasured as e:
        return str(e)


def report(label, new, old_label=None, old=None):
    L = ["# Computing time of %s" % label, ""]
    if old:
        L += ["Compared with %s: **%s**." % (old_label, in_short(verdict(new, old))), ""]
    L += table(new, old)
    L += ["", note()]
    return "\n".join(L + [""])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev", help="version to measure, as for the other suites (suite/library.py)")
    ap.add_argument("--against", default="dev", help="version to compare with, or none")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "timing"))
    args = ap.parse_args()
    cache = os.path.join(ROOT, ".cache", "lib")
    try:
        lib = library.resolve(args.lib, cache)
        new = measure(lib["path"], args.out)
        base = library.resolve(args.against, cache) if args.against != "none" and args.against != args.lib else None
        old = measure(base["path"], args.out) if base else None
    except NotMeasured as e:
        print("not measured: %s" % e)
        return 2
    text = report("%s (%s)" % (args.lib, library.short(lib["sha"])), new, args.against, old)
    with open(os.path.join(args.out, "report.md"), "w") as f:
        f.write(text)
    with open(os.path.join(args.out, "results.json"), "w") as f:
        json.dump({"library": lib, "against": base, "new": new, "old": old}, f, indent=1)
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
