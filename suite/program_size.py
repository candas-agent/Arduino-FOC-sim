#!/usr/bin/env python3
"""How much flash and RAM the library takes on a board (docs/size.md): the small programs of sketches/size are
compiled for an STM32F103 and an Arduino Uno, with the real Arduino core and compiler of each. Nothing is run. Two versions are
compared: the same code gives the same size, to the byte.

    python3 suite/program_size.py                        # simplefoc/Arduino-FOC@dev
    python3 suite/program_size.py --lib dev+pull/123     # a pull request merged into dev, compared with dev
    python3 suite/program_size.py --lib ../Arduino-FOC --against dev
Report: out/size/report.md, out/size/results.json. Exit code: 0, or 2 when a program could not be compiled.
"""
import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import avr  # noqa: E402
import build  # noqa: E402
import library  # noqa: E402
import stm32core  # noqa: E402

ROOT = build.ROOT
CACHE = os.path.join(ROOT, ".cache")
SKETCHES = os.path.join(ROOT, "sketches", "size")
# the compiler that the STM32 Arduino core 2.7.1 installs
GCC = "12.2.1-1.2"
GCC_URL = "https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v%s/xpack-arm-none-eabi-gcc-%s-linux-%s.tar.gz"
GCC_SHA256 = {"x64": "65b52009ff1b7f22f5e030cc04e17e5e7d7f2436a62488aca905062a71d3944c",
              "arm64": "dbf5e36b20f236ead98c6c24daaeafb5ed8b9a7be76895f5e0c7b79cb2b90073"}
CMSIS = ("https://github.com/ARM-software/CMSIS_5", "5.9.0")
PROGRAMS = {"open_loop": "open loop", "encoder": "encoder, speed", "commander": "encoder, position, Commander, monitoring", "hall_current": "Hall sensors, current, Commander",
            "low_side": "Hall sensors, low-side current, 6PWM", "stepper": "stepper, I2C sensor", "hybrid_stepper": "hybrid stepper, SPI sensor"}
# flash, ram: bytes a program can use on the board. without: programs the library has no code for there
BOARDS = {
    "f103": {"title": "F103", "about": "STM32F103RC, STM32 Arduino core " + stm32core.TAG, "flash": 262144, "ram": 49152, "without": [],
             "pins": {"PWM_A": "PA8", "PWM_B": "PA9", "PWM_C": "PA10", "PWM_D": "PA11", "ENABLE_PIN": "PB12", "ENC_A": "PB6", "ENC_B": "PB7",
                      "HALL_A": "PB6", "HALL_B": "PB7", "HALL_C": "PB8", "CURRENT_A": "PA0", "CURRENT_B": "PA1", "SENSOR_CS": "PA4"}},
    "uno": {"title": "Uno", "about": "Arduino Uno (ATmega328P)", "flash": 32256, "ram": 2048, "without": ["low_side"],
            "pins": {"PWM_A": 9, "PWM_B": 10, "PWM_C": 11, "PWM_D": 3, "ENABLE_PIN": 8, "ENC_A": 2, "ENC_B": 3,
                     "HALL_A": 2, "HALL_B": 3, "HALL_C": 4, "CURRENT_A": "A0", "CURRENT_B": "A1", "SENSOR_CS": 7}},
}


class NotMeasured(Exception):
    """The reason, on one line."""


# ------------------------------------------------------------------------------------------------ compilers and cores
def arm_compiler():
    """The folder of arm-none-eabi-g++, downloaded the first time (230 MB)."""
    dest = os.path.join(CACHE, "arm-none-eabi-gcc-" + GCC)
    if os.path.isdir(dest):
        return os.path.join(dest, "bin")
    machine = {"x86_64": "x64", "aarch64": "arm64"}.get(platform.machine())
    if platform.system() != "Linux" or not machine:
        raise NotMeasured("no compiler of the F103 for this computer (Linux only)")
    os.makedirs(CACHE, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        archive = os.path.join(tmp, "gcc.tar.gz")
        try:
            with urllib.request.urlopen(GCC_URL % (GCC, GCC, machine), timeout=120) as r, open(archive, "wb") as f:
                shutil.copyfileobj(r, f)
        except OSError as e:
            raise NotMeasured("the compiler could not be downloaded: %s" % e) from e
        with open(archive, "rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != GCC_SHA256[machine]:
                raise NotMeasured("the compiler downloaded is not the one expected")
        with tarfile.open(archive) as t:
            t.extractall(tmp, filter="tar")
        os.rename(os.path.join(tmp, "xpack-arm-none-eabi-gcc-" + GCC), dest)
    return os.path.join(dest, "bin")


def fetched(url, ref, paths, name):
    """A folder with these paths of a repository, downloaded the first time."""
    dest = os.path.join(CACHE, name)
    if not os.path.isdir(dest):
        os.makedirs(CACHE, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
            part = os.path.join(tmp, "part")
            os.makedirs(part)
            for c in (["init", "-q"], ["remote", "add", "origin", url], ["config", "remote.origin.promisor", "true"],
                      ["config", "remote.origin.partialclonefilter", "blob:none"], ["sparse-checkout", "set", "--no-cone"] + paths,
                      ["fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", ref], ["checkout", "-q", "FETCH_HEAD"]):
                r = subprocess.run(["git"] + c, cwd=part, capture_output=True, text=True)
                if r.returncode:
                    raise NotMeasured("%s could not be downloaded: %s" % (url, r.stderr.strip()[-200:]))
            shutil.rmtree(os.path.join(part, ".git"))
            os.rename(part, dest)
    return dest


def with_ccache(tool):
    """The compiler, through ccache if it is installed: of two versions of the library, only what differs is compiled."""
    return (["ccache"] if shutil.which("ccache") else []) + [tool]


def board_f103():
    """What platform.txt and boards.txt of the core say for the board GENERIC_F103RCTX."""
    bin_dir = arm_compiler()
    core = fetched(stm32core.REPO, stm32core.SHA, ["/cores/arduino/", "/libraries/SPI/", "/libraries/Wire/", "/libraries/SrcWrapper/", "/system/ldscript.ld", "/system/STM32F1xx/",
                                                   "/system/Drivers/STM32F1xx_HAL_Driver/", "/system/Drivers/CMSIS/Device/ST/STM32F1xx/", "/%s/" % stm32core.F1],
                   "stm32-core-unchanged-" + stm32core.SHA[:12])
    cmsis = fetched(*CMSIS, ["/CMSIS/Core/Include/"], "cmsis-" + CMSIS[1])
    variant, device = os.path.join(core, stm32core.F1), "system/Drivers/CMSIS/Device/ST/STM32F1xx"
    dirs = [os.path.join(core, d) for d in (
        "cores/arduino", "cores/arduino/avr", "cores/arduino/stm32", "cores/arduino/stm32/LL", "cores/arduino/stm32/usb", "cores/arduino/stm32/OpenAMP", "cores/arduino/stm32/usb/hid",
        "cores/arduino/stm32/usb/cdc", "system/Drivers/STM32F1xx_HAL_Driver/Inc", "system/Drivers/STM32F1xx_HAL_Driver/Src", "system/STM32F1xx", device + "/Include",
        device + "/Source/Templates/gcc", "libraries/SPI/src", "libraries/Wire/src", "libraries/SrcWrapper/src")] + [variant, os.path.join(cmsis, "CMSIS", "Core", "Include")]
    target = ["-mcpu=cortex-m3", "-mthumb"]
    defines = ["STM32F1xx", "ARDUINO=10819", "ARDUINO_GENERIC_F103RCTX", "ARDUINO_ARCH_STM32", 'BOARD_NAME="GENERIC_F103RCTX"', 'VARIANT_H="variant_generic.h"', "STM32F103xE",
               "HAL_UART_MODULE_ENABLED", "VECT_TAB_OFFSET=0x0", "USE_FULL_LL_DRIVER", "NDEBUG"]
    flags = target + ["-c", "-Os", "-w", "-ffunction-sections", "-fdata-sections", "--param", "max-inline-insns-single=500"] + ["-D" + d for d in defines] + ["-I" + d for d in dirs]
    tool = os.path.join(bin_dir, "arm-none-eabi-")
    return {"gcc": with_ccache(tool + "gcc"), "g++": with_ccache(tool + "g++"), "tool": tool, "ar": tool + "gcc-ar", "flags": flags, "c": ["-std=gnu17"],
            "c++": ["-std=gnu++17", "-fno-threadsafe-statics", "-fno-rtti", "-fno-exceptions", "-fno-use-cxa-atexit"],
            # SPI and Wire in the archive, as PlatformIO: they are in the program only if the library refers to them. The Arduino IDE always links them (docs/size.md)
            "core": [f for x in ("cores/arduino", "libraries/SPI/src", "libraries/Wire/src") for f in avr._sources(os.path.join(core, x))],
            "libraries": avr._sources(variant) + avr._sources(os.path.join(core, "libraries", "SrcWrapper", "src")),
            "link": [tool + "gcc"] + target + ["-Os", "--specs=nano.specs", "-Wl,--defsym=LD_FLASH_OFFSET=0x0", "-Wl,--defsym=LD_MAX_SIZE=%d" % BOARDS["f103"]["flash"],
                                               "-Wl,--defsym=LD_MAX_DATA_SIZE=%d" % BOARDS["f103"]["ram"], "-Wl,--gc-sections", "-Wl,--entry=Reset_Handler", "-Wl,--warn-common",
                                               "-Wl,--default-script=" + os.path.join(variant, "ldscript.ld"), "-Wl,--script=" + os.path.join(core, "system", "ldscript.ld"), "-Wl,--no-warn-rwx-segments"],
            "libs": ["-lc", "-lm", "-lgcc", "-lstdc++"]}


def board_uno():
    """The options of the Arduino IDE for the Uno (suite/avr.py)."""
    if not shutil.which("avr-g++") or not os.path.isdir(avr.CORE):
        raise NotMeasured("not installed: sudo apt-get install gcc-avr avr-libc arduino-core-avr")
    chip, variant, defines = avr.BOARDS["uno"]
    dirs = [os.path.join(avr.CORE, d) for d in ("cores/arduino", "variants/" + variant, "libraries/SPI/src", "libraries/Wire/src", "libraries/Wire/src/utility")]
    return {"gcc": with_ccache("avr-gcc"), "g++": with_ccache("avr-g++"), "tool": "avr-", "ar": "avr-gcc-ar", "flags": avr.FLAGS + ["-mmcu=" + chip] + defines + ["-I" + d for d in dirs],
            "c": ["-std=gnu11"], "c++": avr.CXX_FLAGS, "core": avr._sources(os.path.join(avr.CORE, "cores", "arduino")),
            "libraries": [f for x in ("SPI", "Wire") for f in avr._sources(os.path.join(avr.CORE, "libraries", x, "src"))],
            # a program too large for the chip is measured too: the linker is told of a larger one
            "link": ["avr-gcc", "-Os", "-w", "-flto", "-fuse-linker-plugin", "-Wl,--gc-sections", "-mmcu=" + chip, "-Wl,--defsym=__TEXT_REGION_LENGTH__=0x20000", "-Wl,--defsym=__DATA_REGION_LENGTH__=0x8000"],
            "libs": ["-lm"]}


KITS = {"f103": board_f103, "uno": board_uno}


# ------------------------------------------------------------------------------------------------ compilation
def run(cmd, cwd=None):
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=cwd)
    if r.returncode:
        raise NotMeasured(build.build_error(r.stderr, cwd or "")["line"])
    return r.stdout


def compile_all(kit, sources, out, pool, cwd, more=()):
    """Object files of these sources, in the folder out. The paths are given from cwd: the same file of two versions of the library
    is then the same command."""
    os.makedirs(out, exist_ok=True)

    def one(src):
        obj = os.path.join(out, hashlib.sha1(src.encode()).hexdigest()[:12] + ".o")
        kind = kit["g++"] + kit["flags"] + kit["c++"] if src.endswith((".cpp", ".ino")) else kit["gcc"] + kit["flags"] + (kit["c"] if src.endswith(".c") else ["-x", "assembler-with-cpp"])
        try:
            run(kind + list(more) + (["-include", "Arduino.h", "-x", "c++"] if src.endswith(".ino") else []) + [src, "-o", obj], cwd)
        except NotMeasured as e:  # raised once the others are done: they write in the same folder
            return e
        return obj
    objs = list(pool.map(one, sources))
    for e in objs:
        if isinstance(e, NotMeasured):
            raise e
    return objs


def core_of(board, kit, pool):
    """(archive of the core, object files always linked), compiled the first time."""
    key = hashlib.sha1(repr([kit[k] for k in ("flags", "c", "c++", "core", "libraries", "tool")]).encode()).hexdigest()[:12]
    dest = os.path.join(CACHE, "size-core-%s-%s" % (board, key))
    if not os.path.isdir(dest):
        with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
            part = os.path.join(tmp, "part")
            objs = compile_all(kit, kit["core"], os.path.join(tmp, "core"), pool, tmp)
            compile_all(kit, kit["libraries"], part, pool, tmp)
            run([kit["ar"], "rcs", os.path.join(part, "core.a")] + objs)
            os.rename(part, dest)
    return os.path.join(dest, "core.a"), avr._sources(dest, (".o",))


def sizes(kit, elf):
    """{"flash": bytes written in the flash, "ram": bytes of the variables, without the stack}"""
    run([kit["tool"] + "objcopy", "-O", "binary", "-R", ".eeprom", elf, elf + ".bin"])
    sections = dict(re.findall(r"^(\.\w+)\s+(\d+)", run([kit["tool"] + "size", "-A", elf]), re.M))
    return {"flash": os.path.getsize(elf + ".bin"), "ram": sum(int(sections.get(s, 0)) for s in (".data", ".bss", ".noinit"))}


def measure(lib, jobs=os.cpu_count() or 1):
    """{board: {program: {"flash", "ram"}, or {"why": reason}}} of a folder of the library."""
    lib, res = os.path.realpath(lib), {}
    os.makedirs(CACHE, exist_ok=True)
    with ThreadPoolExecutor(jobs) as pool, tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        for board, b in BOARDS.items():
            programs = [p for p in PROGRAMS if p not in b["without"]]
            try:
                kit = KITS[board]()
                archive, objs = core_of(board, kit, pool)
                more = ["-Isrc"]
                objs = objs + compile_all(kit, [os.path.relpath(s, lib) for s in avr._sources(os.path.join(lib, "src"))], os.path.join(tmp, board), pool, lib, more)
            except NotMeasured as e:
                res[board] = {p: {"why": str(e)} for p in programs}
                continue

            def one(program):
                try:
                    out = os.path.join(tmp, board + "-" + program)
                    sketch = compile_all(kit, [os.path.join(SKETCHES, program + ".ino")], out, _Here, lib, more + ["-D%s=%s" % x for x in b["pins"].items()])
                    elf = os.path.join(out, "program.elf")
                    run(kit["link"] + ["-o", elf] + sketch + ["-Wl,--start-group"] + objs + [archive] + kit["libs"] + ["-Wl,--end-group"])
                    return sizes(kit, elf)
                except NotMeasured as e:
                    return {"why": str(e)}
            res[board] = dict(zip(programs, pool.map(one, programs)))
    return res


class _Here:
    """One file, without the pool that is already busy with this program."""
    map = staticmethod(map)


# ------------------------------------------------------------------------------------------------ comparison
def both(new, old, board):
    """{program: (new, old)} of those measured in both."""
    return {p: (x, old[board][p]) for p, x in new[board].items() if "flash" in x and "flash" in old[board].get(p, {})}


def verdict(new, old):
    """{board: {"least", "most": change of the flash [bytes], the smallest and the largest of the programs, "broken": number of programs that
    compile with the old version only, "too_big": number of programs that fit in the flash with the old version only}}; "least" is None if there is nothing to compare."""
    out = {}
    for b, x in BOARDS.items():
        pairs = both(new, old, b)
        change = [n["flash"] - o["flash"] for n, o in pairs.values()]
        out[b] = {"least": min(change, default=None), "most": max(change, default=None),
                  "broken": sum("why" in new[b].get(p, {}) for p, o in old[b].items() if "flash" in o),
                  "too_big": sum(o["flash"] <= x["flash"] < n["flash"] for n, o in pairs.values())}
    return out


def same(v):
    return all(x["least"] == x["most"] == 0 and not x["broken"] for x in v.values())


def say(v):
    """A verdict in a few words, one text for each board."""
    out = []
    for b, x in v.items():
        text = []
        if x["least"] is not None:
            text.append("%+d" % x["most"] if x["least"] == x["most"] else "%+d to %+d" % (x["least"], x["most"]))
            text[0] = "same" if text[0] == "+0" else text[0]
        if x["too_big"]:
            text.append("%d no longer fit%s" % (x["too_big"], "s" if x["too_big"] == 1 else ""))
        if x["broken"]:
            text.append("%d do%s not compile" % (x["broken"], "es" if x["broken"] == 1 else ""))
        out.append("%s %s" % (BOARDS[b]["title"], ", ".join(text) or "not measured"))
    return out


def table(new, old=None):
    """The lines of a table: one row for each program and board."""
    L = ["| Board | Program | Flash | %sRAM |%s" % ("Change | " if old else "", " Change |" if old else ""), "|---|---|" + "---:|" * (4 if old else 2)]
    whys = {}
    for b, x in BOARDS.items():
        for p in [p for p in PROGRAMS if p in new[b]]:
            n = new[b][p]
            if "why" in n:
                whys.setdefault(n["why"], []).append("%s, %s" % (x["title"], PROGRAMS[p]))
                cells = ["does not compile"] + [""] * (3 if old else 1)
            else:
                o, cells = (old or {}).get(b, {}).get(p, {}), []
                for k in ("flash", "ram"):
                    cells.append("%d%s" % (n[k], " **(too big)**" if n[k] > x[k] else ""))
                    if old:
                        d = n[k] - o[k] if k in o else None
                        cells.append("new" if d is None else "=" if not d else "**%+d**" % d)
            L.append("| %s | %s | %s |" % (x["title"], PROGRAMS[p], " | ".join(cells)))
    for why, where in whys.items():
        L += ["", "%s: `%s`" % ("; ".join(where), why.replace("`", "'"))]
    return L


def note():
    return "Bytes. %s. The RAM is the one of the variables, without the stack. The Uno has %d bytes for a program and %d of RAM." % (
        "; ".join("%s: %s" % (x["title"], x["about"]) for x in BOARDS.values()), BOARDS["uno"]["flash"], BOARDS["uno"]["ram"])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lib", default="dev", help="version to measure, as for the other suites (suite/library.py)")
    ap.add_argument("--against", default=None, help="version it is compared with (default: dev, or the first one of a merge); none: no comparison")
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "size"))
    args = ap.parse_args()
    lib = library.resolve(args.lib, os.path.join(CACHE, "lib"))
    against = args.against or (args.lib.split("+")[0] if "+" in args.lib else "none" if args.lib == "dev" else "dev")
    new, old = measure(lib["path"]), None
    L = ["# Size of the programs with %s" % args.lib, ""]
    if against != "none":
        old = measure(library.resolve(against, os.path.join(CACHE, "lib"))["path"])
        L += ["Flash compared with %s: **%s**." % (against, "; ".join(say(verdict(new, old)))), ""]
    text = "\n".join(L + table(new, old) + ["", note(), ""])
    os.makedirs(args.out, exist_ok=True)
    with open(os.path.join(args.out, "report.md"), "w") as f:
        f.write(text)
    with open(os.path.join(args.out, "results.json"), "w") as f:
        json.dump({"library": lib["sha"], "new": new, "old": old}, f, indent=1)
    print(text)
    return 2 if any("why" in x for b in new.values() for x in b.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
