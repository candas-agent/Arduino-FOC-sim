"""Compile the library and the example sketches for the PC, against the simulated hardware (sim/).

Every generic source of the library is compiled (src/**/*.cpp except hardware_specific/), plus the generic weak
hardware API files (drivers/ and current_sense/hardware_specific/generic_mcu.cpp); sim/hal.cpp overrides the
functions it simulates. Sketches are compiled as they are, with Arduino.h included first as the Arduino IDE does.
Same compiler + same flags + same sources = the same binary: results are reproducible bit for bit.
"""
import hashlib
import re
import os
import platform
import subprocess
from concurrent.futures import ThreadPoolExecutor

import esp32core
import gd32core
import stm32core

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM = os.path.join(ROOT, "sim")
CXX = os.environ.get("CXX", "g++")
# -ffp-contract=off: no fused multiply-add, the same float results on every x86-64 / arm64 host
FLAGS = ["-O2", "-std=c++17", "-ffp-contract=off", "-ffunction-sections", "-fdata-sections", "-DARDUINO=10800", "-w"]


# "32": unsigned long and pointers of 32 bits as on the MCUs (micros() wraps after 71.6 min); SSE floats as the FPU
ARCH_FLAGS = {"64": [], "32": ["-m32", "-msse2", "-mfpmath=sse"]}
# "checked": the compiler reports reads outside a table and float to integer conversions that do not fit, to two
# functions that the sketch must define (sketches/targeted_limits)
ARCH_FLAGS["checked"] = ["-fsanitize=bounds,float-cast-overflow"]
# "stm32": 32-bit ARM code. The library and the sketch get the options of the STM32 Arduino core (platform.txt) for a
# Cortex-M4 with FPU (STM32G4 / F4): the compiler then writes the same instructions as for the board. The simulator keeps
# FLAGS. One difference, on purpose: the core lets the compiler fuse multiply and add (one rounding instead of two), here
# -ffp-contract=off keeps the numbers of the PC, so one reference serves both. Runs on an ARM machine that accepts 32-bit
# programs, or through qemu-user (about 25 times slower)
STM32_CXX = os.environ.get("STM32_CXX", "arm-linux-gnueabihf-g++-13")
STM32_ABI = ["-fshort-enums", "-fno-pie"]  # the same for the simulator: both exchange enums
_CORE = ["-mthumb", "-Os", "-std=gnu++17", "-fno-threadsafe-statics",
         "-fno-rtti", "-fno-exceptions", "-fno-use-cxa-atexit", "--param", "max-inline-insns-single=500", "-DNDEBUG",
         "-fno-stack-protector", "-U_FORTIFY_SOURCE"]
ARCH_FLAGS["stm32"] = STM32_ABI + ["-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"] + _CORE
# "stm32-nofpu": the same for a Cortex-M3, without FPU (STM32F1): __ARM_FP is not defined, so the library takes the code it has
# for these processors, and each operation on a float is a call to a function of the compiler, as on the board. These functions
# round as an FPU does: same numbers, same reference. Their arguments are in other registers than with an FPU: another
# compiler, whose libraries expect that, for the whole program. The simulator itself still uses the FPU of the ARM machine
NOFPU_CXX = os.environ.get("NOFPU_CXX", "arm-linux-gnueabi-g++-13")
NOFPU_ABI = STM32_ABI + ["-march=armv7-a", "-mfpu=vfpv3-d16", "-mfloat-abi=softfp", "-mthumb"]
NOFPU_CORE = STM32_ABI + ["-mcpu=cortex-m3", "-mfloat-abi=soft"] + _CORE
# Cortex-M0 and M0+ (STM32F0, G0): only the first Thumb instructions. The tables of a switch would need functions that the
# library of the Linux compiler does not have
M0_CORE = STM32_ABI + ["-mcpu=cortex-m0plus", "-mfloat-abi=soft", "-fno-jump-tables"] + _CORE
ARCH_FLAGS["stm32-nofpu"] = NOFPU_CORE
for _a in ("stm32", "stm32-nofpu"):
    ARCH_FLAGS[_a + "_checked"] = ARCH_FLAGS[_a] + ARCH_FLAGS["checked"]
# --build of the suites: what the generic code of the library is compiled for
BUILDS = {"computer": "64", "stm32": "stm32", "stm32-nofpu": "stm32-nofpu"}
BUILD_HELP = "stm32: everything compiled as for a board, run by an ARM machine (docs/phased.md); stm32-nofpu: for a board without FPU"
# "f103", "g431", "esc1": the library as for this STM32 board, its STM32 files and the code of ST included, on the
# simulated registers of sim/stm32/board (docs/stm32.md). "_irq": built with SIMPLEFOC_STM32_ADC_INTERRUPT. The addresses
# of the peripherals need 32-bit pointers
# "gd32f130": a GD32 with its own Arduino core and the code of GigaDevice, on the same simulated registers
# "gd32f130_stop": built with the emergency stop pin of the GD32 code of the library
BOARD_ARCH = {b + i: (b, i) for b in [*stm32core.BOARDS, *gd32core.BOARDS] for i in ("", "_irq")}
BOARD_ARCH.update({b + "_stop": (b, "_stop") for b in gd32core.BOARDS})
for _a, (_b, _i) in list(BOARD_ARCH.items()):
    # -UNDEBUG: _Error_Handler() of the core is then a function, which sim/stm32/board/mcu.cpp makes visible, not an empty endless loop
    _more = ["-std=gnu++17", "-fpermissive", "-UNDEBUG"] + (["-DSIMPLEFOC_%s_ADC_INTERRUPT" % ("GD32" if _b in gd32core.BOARDS else "STM32")] if _i == "_irq" else
                                                                    ["-DTIMER_BLDC_EMERGENCY_SHUTDOWN_PIN=PB12"] if _i else [])
    ARCH_FLAGS[_a] = ARCH_FLAGS["32"] + _more
    ARCH_FLAGS["stm32_" + _a] = (NOFPU_CORE if _b in gd32core.BOARDS else ARCH_FLAGS["stm32"] if stm32core.has_fpu(_b) else M0_CORE if stm32core.cortex_m0(_b) else NOFPU_CORE) + _more
    BOARD_ARCH["stm32_" + _a] = (_b, _i)


# "esp32", "esp32s3"...: the library as for this board, its ESP32 files and the PWM drivers of Espressif included, on the simulated
# registers of sim/esp32 (docs/esp32.md). 32 bits, as the processor
ESP32_ARCH = {}
for _b in esp32core.BOARDS:
    for _p, _from in (("", "32"), ("stm32_", "stm32")):  # stm32_: run by an ARM machine
        ESP32_ARCH[_p + _b] = _b
        ARCH_FLAGS[_p + _b] = ARCH_FLAGS[_from] + ["-std=gnu++17", "-fpermissive", "-UNDEBUG"]


def board_code(arch):
    """The module that gives the code of the maker of this board."""
    return gd32core if BOARD_ARCH[arch][0] in gd32core.BOARDS else stm32core


OWN_CODE = {**BOARD_ARCH, **ESP32_ARCH}  # the simulated processors: their own code in the library is compiled


def on_arm(target):
    """The programs run as ARM code: --build stm32, or an ARM computer."""
    return target.startswith("stm32") or platform.machine() in ("aarch64", "arm64")


def arch_of(how, arch):
    """What a sketch is compiled for with --build how. arch: what it asks for: 64, 32, checked, no_fpu or an STM32. An STM32 has an FPU or
    not whatever the --build; on a computer, no_fpu is a normal build: __ARM_FP is not defined there either."""
    if how == "computer":
        return "64" if arch == "no_fpu" else arch
    if arch in BOARD_ARCH or arch in ESP32_ARCH:
        return "stm32_" + arch
    if arch == "no_fpu":
        return "stm32-nofpu"
    return BUILDS[how] + ("_checked" if arch == "checked" else "")  # always 32 bits


def no_fpu(arch):
    """ARM code for a processor without FPU."""
    return arch.startswith("stm32-nofpu") or arch.startswith("stm32_") and arch in BOARD_ARCH and (
        board_code(arch) is gd32core or not stm32core.has_fpu(BOARD_ARCH[arch][0]))


def compiler(arch):
    return NOFPU_CXX if no_fpu(arch) else STM32_CXX if arch.startswith("stm32") else CXX


def objcopy(arch):
    """The tool that rewrites a compiled file, of the same family as the compiler."""
    return re.sub(r"g\+\+(-\d+)?$", "objcopy", compiler(arch)) if arch.startswith("stm32") else "objcopy"


def compile_command(src, obj, more, arch="64"):
    """The command that compiles one file; more: include paths and defines."""
    simulator = src.startswith(SIM + os.sep)
    own = NOFPU_ABI if no_fpu(arch) else STM32_ABI if arch.startswith("stm32") else ARCH_FLAGS[arch]
    return [compiler(arch)] + FLAGS + (own if simulator else ARCH_FLAGS[arch]) + more + ["-c", src, "-o", obj]


def compile_file(src, obj, more, arch="64"):
    """Compiles one file. Returns None or the compiler error."""
    r = subprocess.run(compile_command(src, obj, more, arch), capture_output=True, text=True)
    if r.returncode == 0 and arch.startswith("stm32"):
        # the linker refuses to mix microcontroller (M) and Linux (A) code, which share these instructions: without the
        # attributes it does not know
        r = subprocess.run([objcopy(arch), "--remove-section", ".ARM.attributes", obj],
                           capture_output=True, text=True)
    return None if r.returncode == 0 else r.stderr or "%s: the compiler failed (exit code %d)" % (src, r.returncode)


def compiler_version(arch="64"):
    try:
        return subprocess.run([compiler(arch), "--version"], capture_output=True, text=True).stdout.splitlines()[0]
    except (OSError, IndexError):
        return "unknown"


def api_flags(lib):
    """Library versions before v2.3.0 have another hardware API (no driver parameter structure)."""
    try:
        with open(os.path.join(lib, "src", "drivers", "hardware_api.h")) as f:
            return [] if "void* _configure3PWM" in f.read() else ["-DSIM_HWAPI_V22"]
    except OSError:
        return []


def includes(lib, arch="64"):
    if arch in ESP32_ARCH:
        core = esp32core.fetch(os.path.join(ROOT, ".cache"))
        return esp32core.flags(core, ESP32_ARCH[arch], SIM) + ["-I", os.path.join(SIM, "model"), "-I", os.path.join(lib, "src")]
    if arch in BOARD_ARCH:
        code = board_code(arch)
        core = code.fetch(os.path.join(ROOT, ".cache"))
        return code.flags(core, BOARD_ARCH[arch][0], SIM) + ["-I", os.path.join(SIM, "model"), "-I", os.path.join(lib, "src")]
    return ["-I", os.path.join(SIM, "arduino"), "-I", os.path.join(SIM, "model"), "-I", os.path.join(SIM, "stm32"),
            "-I", os.path.join(lib, "src")] + \
        api_flags(lib)


def code_family(arch):
    return stm32core.BOARDS.get(BOARD_ARCH[arch][0], {}).get("family")


def _model_includes(arch, inc):
    """The simulated microcontroller is written with the headers of ST; that of a GD32 starts from a STM32F103 (sim/gd32/chip.h)."""
    if board_code(arch) is stm32core:
        return inc
    core = stm32core.fetch(os.path.join(ROOT, ".cache"))
    return stm32core.flags(core, "f103c8", SIM) + ["-D" + x for x in gd32core.BOARDS[BOARD_ARCH[arch][0]]["defines"]] + [
        "-I", os.path.join(SIM, "gd32"), "-I", os.path.join(SIM, "model")]


def library_sources(lib, arch="64"):
    src = os.path.join(lib, "src")
    out = []
    for d, _, files in os.walk(src):
        rel = os.path.relpath(d, src)
        path = rel.split(os.sep)
        if "hardware_specific" in path and not (arch in BOARD_ARCH and ("gd32" if board_code(arch) is gd32core else "stm32") in path or arch in ESP32_ARCH and "esp32" in path):
            continue
        out += [os.path.join(d, f) for f in files if f.endswith(".cpp")]
    out += [os.path.join(src, "drivers", "hardware_specific", "generic_mcu.cpp"),
            os.path.join(src, "current_sense", "hardware_specific", "generic_mcu.cpp")]
    return sorted(p for p in out if os.path.exists(p))


def build_error(text, lib):
    """A build failure for the reports: {"line": the first error on one line, file:line first, "text": the whole
    message}, with paths relative to the library or to this repository."""
    for root in (lib, ROOT):
        text = text.replace(os.path.join(os.path.abspath(root), ""), "").replace(os.path.join(root, ""), "")
    text = text.strip()
    lines = text.splitlines() or ["unknown build error"]
    first = next((ln for ln in lines if re.search(r"\berror: ", ln)), lines[0])
    m = re.search(r"undefined reference to [`'\u2018\"](.*)['\u2019]", text)
    if m and first.startswith("collect2"):  # the linker names the symbol on another line
        first = "link error: undefined reference to %s" % m.group(1)
    return {"line": " ".join(first.split()), "text": text}


def fpu_math(obj):
    """The mathematical functions of the ARM compiler with FPU, in one object file, for sim/nofpu_math.cpp. Returns None or an error."""
    with open(os.path.join(SIM, "nofpu_math.cpp")) as f:
        names = sorted(set(re.findall(r"^extern .*? fpu_(\w+)\(|\b(?:ONE|TWO)\((\w+)\)", re.sub(r"#define.*", "", f.read()), re.M)))
    names = [a or b for a, b in names]
    part = "%s.%d.o" % (obj, os.getpid())
    libm = subprocess.run([STM32_CXX, "-print-file-name=libm.a"], capture_output=True, text=True).stdout.strip()
    r = subprocess.run([STM32_CXX, "-r", "-nostdlib", "-o", part] + ["-Wl,-u," + n for n in names] + [libm], capture_output=True, text=True)
    if r.returncode == 0:
        r = subprocess.run([objcopy("stm32"), "--remove-section", ".ARM.attributes"] + [
            x for n in names for x in ("--redefine-sym", "%s=fpu_%s" % (n, n), "--keep-global-symbol", "fpu_" + n)] + [part], capture_output=True, text=True)
    if r.returncode == 0:
        os.replace(part, obj)
    return r.stderr if r.returncode else None


def _compile(args):
    src, obj, inc, reuse, arch = args
    if reuse and os.path.exists(obj) and os.path.getmtime(obj) >= os.path.getmtime(src):
        return None
    part = "%s.%d.o" % (obj, os.getpid())  # never a half written file for another run on this computer
    err = compile_file(src, part, inc, arch)
    if not err:
        os.replace(part, obj)
    return err


def build_library(lib, build_dir, jobs, reuse=False, arch="64"):
    """Compiles the library and the simulator once. Returns the object files and {source file: build_error} for the
    files that do not compile: they are left out, so the sketches that do not need them still build and run. reuse: keep object files of an
    earlier build (only for a fetched commit, which cannot change; a local checkout is always rebuilt)."""
    # the object files depend on the library, the compiler, the flags and the simulated Arduino headers
    h = hashlib.sha1(("%s|%s|%s|%s|%s" % (lib, compiler(arch), FLAGS, api_flags(lib), ARCH_FLAGS[arch] + (NOFPU_ABI if no_fpu(arch) else []))).encode())
    st = hashlib.sha1()  # the code of ST does not depend on the library: compiled once for all of them
    if arch in BOARD_ARCH:
        code = board_code(arch)
        made_by = stm32core.version() + (code.version() if code is not stm32core else "")
        h.update((arch + made_by).encode())
        options = " ".join(x for x in code.flags("", BOARD_ARCH[arch][0], "") if x.startswith("-D")).encode()
        h.update(options)
        st.update(options)
        st.update(("%s|%s|%s|%s|%s" % (arch.replace("_irq", ""), compiler(arch), FLAGS, ARCH_FLAGS[arch.replace("_irq", "")], made_by)).encode())
    if arch in ESP32_ARCH:
        h.update((arch + esp32core.version() + " ".join(esp32core.BOARDS[ESP32_ARCH[arch]]["defines"])).encode())
    gd = ("gd32", os.path.join("gd32", "board")) if arch in BOARD_ARCH and board_code(arch) is gd32core else ()
    for d in ("arduino", "model") + gd + ((".", os.path.join("stm32", "board")) if arch in BOARD_ARCH else (".", "esp32", os.path.join("esp32", "idf")) if arch in ESP32_ARCH else ()):
        for f in sorted(os.listdir(os.path.join(SIM, d))):
            if f.endswith(".h"):
                with open(os.path.join(SIM, d, f), "rb") as fh:
                    text = fh.read()
                h.update(text)
                st.update(text)
    key = h.hexdigest()[:10]
    obj_dir = os.path.join(build_dir, "obj-" + key)
    os.makedirs(obj_dir, exist_ok=True)
    inc = includes(lib, arch)
    work = []
    for s in library_sources(lib, arch):
        rel = os.path.relpath(s, lib).replace(os.sep, "_").replace(".", "_")
        work.append((s, os.path.join(obj_dir, rel + ".o"), inc, reuse, arch))
    own = inc
    if arch in BOARD_ARCH:
        own = includes(lib) + ["-DSIM_MCU"]
        st_dir = os.path.join(build_dir, "st-" + st.hexdigest()[:10])
        os.makedirs(st_dir, exist_ok=True)
        work.append((os.path.join(SIM, "stm32", "board", "mcu.cpp"), os.path.join(obj_dir, "sim_mcu.o"), _model_includes(arch, inc), False, arch))
        for s in code.sources(code.fetch(os.path.join(ROOT, ".cache")), BOARD_ARCH[arch][0]):
            first = [] if "_hal_" in os.path.basename(s) else ["-include", "Arduino.h"]
            work.append((s, os.path.join(st_dir, os.path.basename(s) + ".o"), inc + first + ["-x", "c++"], True, arch))
    if arch in ESP32_ARCH:
        own = includes(lib) + ["-DSIM_MCU"]
        work.append((os.path.join(SIM, "esp32", "mcu.cpp"), os.path.join(obj_dir, "sim_mcu.o"), inc + ["-std=gnu++17"], False, arch))
        for s in esp32core.sources(esp32core.fetch(os.path.join(ROOT, ".cache")), ESP32_ARCH[arch]):
            work.append((s, os.path.join(obj_dir, "idf_" + os.path.basename(s) + ".o"), inc + ["-x", "c", "-std=gnu17"], reuse, arch))
    for s in ("model/plant.cpp", "model/stepper.cpp", "hal.cpp"):
        work.append((os.path.join(SIM, s), os.path.join(obj_dir, "sim_" + os.path.basename(s) + ".o"), own, False, arch))
    if no_fpu(arch):
        work.append((os.path.join(SIM, "nofpu_math.cpp"), os.path.join(obj_dir, "sim_nofpu_math.o"), ["-fno-builtin"], False, arch))
    with ThreadPoolExecutor(jobs) as ex:
        errors = list(ex.map(_compile, work))
    if no_fpu(arch):
        work.append((os.path.join(SIM, "nofpu_math.cpp"), os.path.join(obj_dir, "sim_fpu_math.o")))
        errors.append(fpu_math(work[-1][1]))
    failed = {}
    for w, e in zip(work, errors):
        if e:
            failed[os.path.relpath(w[0], ROOT if w[0].startswith(SIM + os.sep) else lib)] = build_error(e, lib)
    return [w[1] for w, e in zip(work, errors) if not e], failed


def driver_sources(drivers, dirs):
    """.cpp files of the given folders of the Arduino-FOC-drivers library (e.g. encoders/smoothing)."""
    out = []
    for d in dirs:
        full = os.path.join(drivers, "src", d)
        out += sorted(os.path.join(full, f) for f in os.listdir(full) if f.endswith(".cpp"))
    return out


WRAP = "-Wl,--wrap=_Z19_writeDutyCycle2PWMffPv,--wrap=_Z19_writeDutyCycle4PWMffffPv,--wrap=_Z19_writeDutyCycle3PWMfffPv,--wrap=_Z19_writeDutyCycle6PWMfffP10PhaseStatePv"  # sim/duty_time.h


def prototypes(ino, dst):
    """Copy of a sketch with what the Arduino IDE adds: the declarations of its functions, before the first one, so that a
    function can be called above its definition. Same line numbers in the messages of the compiler."""
    with open(ino) as f:
        text = f.read()
    # comments, strings and characters blanked, same length
    bare = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', lambda m: re.sub(r"[^\n]", " ", m.group()), text, flags=re.S)
    found = [m for m in re.finditer(r"^((?:[A-Za-z_]\w*[ \t*&]+)+)([A-Za-z_]\w*)[ \t]*\(([^(){};=]*)\)\s*\{", bare, re.M)
             if m.group(1).split()[0] not in ("else", "return", "struct", "class", "enum", "template")]
    with open(dst, "w") as f:
        if not found:
            f.write('#line 1 "%s"\n%s' % (ino, text))
            return
        at = found[0].start()
        f.write('#line 1 "%s"\n%s' % (ino, text[:at]))
        f.write("".join("%s%s(%s);\n" % (m.group(1), m.group(2), " ".join(m.group(3).split())) for m in found))
        f.write('#line %d "%s"\n%s' % (text.count("\n", 0, at) + 1, ino, text[at:]))


def build_example(lib, ino, objs, out, arch="64", drivers=None, driver_dirs=(), defines=None):
    """Compiles one sketch unmodified and links it with the library (and, for sketches that use them, the given
    folders of the Arduino-FOC-drivers library). Returns None or the compiler error."""
    os.makedirs(os.path.dirname(out), exist_ok=True)
    obj = out + ".sketch.o"
    inc = includes(lib, arch) + (["-I", os.path.join(drivers, "src")] if drivers else [])
    dflags = ["-D%s=%s" % (k, v) for k, v in sorted((defines or {}).items())]  # sketch settings (tests/examples.yaml)
    err = compile_file(ino, obj, inc + dflags + ["-include", "Arduino.h", "-x", "c++"], arch)
    if err:
        return err
    objs = list(objs)
    for k, src in enumerate(driver_sources(drivers, driver_dirs) if drivers else []):
        o = "%s.drivers%d.o" % (out, k)
        err = compile_file(src, o, inc, arch)
        if err:
            return "%s\n%s" % (src, err)
        objs.append(o)
    # --gc-sections: library functions the sketch never reaches are dropped, so a hardware function an old library
    # version declares but its generic code does not define (e.g. low-side sense before v2.2) does not stop the link
    # checked: without the run-time library of the compiler; stm32: a complete program, no ARM library to install
    link = [] if arch == "checked" else ["-static", "-no-pie"] if arch.startswith("stm32") else ARCH_FLAGS[arch]
    if arch in ESP32_ARCH:
        link = link + [WRAP]
    if arch in BOARD_ARCH:
        # H7: its peripherals end at 0x5c002000, where Linux puts a program that can be placed anywhere (-pie): put it at 0x08048000
        if code_family(arch) == "H7" and "-no-pie" not in link:
            link = link + ["-no-pie"]
        link = link + [WRAP + (",--wrap=pinmap_pinout" if board_code(arch) is stm32core else "")]  # sim/stm32/board/mcu.cpp
    r = subprocess.run([compiler(arch)] + link + ["-Wl,--gc-sections", "-o", out] + objs + [obj], capture_output=True, text=True)
    return r.stderr if r.returncode else None


# "derive:" (tests/examples.yaml): the library examples carry other hardware commented out under the lines they use
# (//StepperMotor motor = ...; //StepperDriver4PWM driver = ...; //MagneticSensorI2C sensor = ...). The version of an
# example with this hardware is made at build time from the tested library version: the lines used are commented out
# and the others used instead, nothing else changes (same line numbers, compiler messages point to the example itself).
def _swap(used, other):
    return [(re.compile(r"^(\s*)(%s\s*=.*)$" % used), r"\1//\2"),
            (re.compile(r"^(\s*)//\s*(%s\s*=.*)$" % other), r"\1\2")]


DERIVE = {
    "stepper": _swap(r"BLDCMotor\s+motor", r"StepperMotor\s+motor") +
    _swap(r"BLDCDriver3PWM\s+driver", r"StepperDriver4PWM\s+driver"),
    "i2c": _swap(r"MagneticSensorSPI\s+sensor", r"MagneticSensorI2C\s+sensor"),
    "analog": _swap(r"MagneticSensorSPI\s+sensor", r"MagneticSensorAnalog\s+sensor"),
}


def derive(kind, src, dst):
    """Writes the version of example src for this hardware to dst. Returns None or an error (lines not found exactly
    once)."""
    with open(src) as f:
        lines = f.read().split("\n")
    swaps = DERIVE[kind]
    count = [0] * len(swaps)
    for i, ln in enumerate(lines):
        for k, (pat, rep) in enumerate(swaps):
            if pat.match(ln):
                lines[i] = pat.sub(rep, ln)
                count[k] += 1
                break
    if count != [1] * len(swaps):
        return "%s: %s version not made, expected each of the lines to swap once, found %s" % (src, kind, count)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w") as f:
        f.write('#line 1 "%s"\n' % src + "\n".join(lines))
    return None
