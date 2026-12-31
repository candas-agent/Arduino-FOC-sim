"""Arduino Uno and Mega (docs/chips.md): the library and a sketch compiled into the program of the chip, run by the emulator simavr with
the simulated motor (sim/chips/avr_runner.cpp). Needs the Ubuntu packages PACKAGES."""
import hashlib
import os
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM = os.path.join(ROOT, "sim")
PACKAGES = "gcc-avr avr-libc arduino-core-avr libsimavr-dev libelf-dev"
CORE = os.environ.get("ARDUINO_AVR", "/usr/share/arduino/hardware/arduino/avr")
BOARDS = {
    "uno": ("atmega328p", "standard", ["-DARDUINO_AVR_UNO"]),
    # the current sense, an encoder and a motor only fit in the 32 kB of an Uno with smaller, slower function calls
    "uno_inline": ("atmega328p", "standard", ["-DARDUINO_AVR_UNO", "-DWITH_CURRENT", "-mcall-prologues"]),
    "mega": ("atmega2560", "mega", ["-DARDUINO_AVR_MEGA2560"]),
}
# the options of the Arduino IDE; -w: the warnings of the core and the library are not looked at here
FLAGS = ["-c", "-Os", "-w", "-ffunction-sections", "-fdata-sections", "-flto", "-DF_CPU=16000000L", "-DARDUINO=10819", "-DARDUINO_ARCH_AVR"]
CXX_FLAGS = ["-std=gnu++11", "-fpermissive", "-fno-exceptions", "-fno-threadsafe-statics"]


def missing():
    """None, or what this computer needs to play these cases."""
    if shutil.which("avr-g++") and os.path.isdir(CORE) and os.path.exists("/usr/include/simavr/sim_avr.h"):
        return None
    return "not installed: sudo apt-get install " + PACKAGES


def _run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    return r.stderr or "%s failed" % cmd[0] if r.returncode else None


def _flags(lib, arch):
    chip, variant, more = BOARDS[arch]
    dirs = [CORE + "/cores/arduino", CORE + "/variants/" + variant, CORE + "/libraries/SPI/src", CORE + "/libraries/Wire/src",
            CORE + "/libraries/Wire/src/utility", os.path.join(lib, "src"), os.path.join(SIM, "chips")]
    return FLAGS + ["-mmcu=" + chip] + more + [x for d in dirs for x in ("-I", d)]


def _compile(src, obj, flags):
    part = "%s.%d.o" % (obj, os.getpid())
    kind = ["avr-g++"] + flags + CXX_FLAGS if src.endswith((".cpp", ".ino")) else ["avr-gcc"] + flags
    more = ["-include", "Arduino.h", "-x", "c++"] if src.endswith(".ino") else ["-x", "assembler-with-cpp"] if src.endswith(".S") else []
    err = _run(kind + more + ["-o", part, src])
    if not err:
        os.replace(part, obj)
    return err


def _sources(top, ends=(".c", ".cpp", ".S")):
    return sorted(os.path.join(d, f) for d, _, files in os.walk(top) for f in files if f.endswith(ends))


def build_library(lib, build_dir, jobs, reuse=False, arch="mega"):
    """As build.build_library(): (object files, {source file: error})."""
    flags = _flags(lib, arch)
    d = os.path.join(build_dir, "avr-%s-%s" % (arch, hashlib.sha1(repr((lib, flags, CXX_FLAGS)).encode()).hexdigest()[:10]))
    os.makedirs(d, exist_ok=True)
    work = [(s, os.path.join(d, "core_" + os.path.basename(s) + ".o"), True)
            for t in ("cores/arduino", "libraries/SPI/src", "libraries/Wire/src") for s in _sources(os.path.join(CORE, t))]
    work += [(s, os.path.join(d, os.path.relpath(s, lib).replace(os.sep, "_") + ".o"), reuse) for s in _sources(os.path.join(lib, "src"))]
    with ThreadPoolExecutor(jobs) as ex:
        errors = list(ex.map(lambda w: None if w[2] and os.path.exists(w[1]) else _compile(w[0], w[1], flags), work))
    return [w[1] for w, e in zip(work, errors) if not e], {os.path.relpath(w[0], lib): {"text": e} for w, e in zip(work, errors) if e}


def build_sketch(lib, ino, objs, out, arch):
    """Makes `out`, a small script that plays the program of the chip: run as the other test programs. Returns None or the error."""
    os.makedirs(os.path.dirname(out), exist_ok=True)
    runner, elf = os.path.join(os.path.dirname(out), "avr-runner"), out + ".elf"
    err = _compile(ino, out + ".sketch.o", _flags(lib, arch)) or \
        _run(["avr-gcc", "-Os", "-w", "-flto", "-fuse-linker-plugin", "-Wl,--gc-sections"] + BOARDS[arch][2][2:] + ["-mmcu=" + BOARDS[arch][0], "-o", elf, out + ".sketch.o"] + objs + ["-lm"]) or \
        _run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-o", runner, os.path.join(SIM, "chips", "avr_runner.cpp"), os.path.join(SIM, "model", "plant.cpp"), "-lsimavr", "-lelf"])
    if err:
        return err
    with open(out, "w") as f:
        f.write('#!/bin/sh\nexec "%s" "%s" "$@"\n' % (os.path.abspath(runner), os.path.abspath(elf)))
    os.chmod(out, 0o755)
    return None
