"""The code of ST and of the STM32 Arduino core, for the tests that run the library's own STM32 code on simulated registers
(sim/stm32/board): fetched at run time from github.com/stm32duino/Arduino_Core_STM32 (BSD-3-Clause / Apache-2.0), the exact
version below, into .cache/. Only the few folders used are downloaded (about 40 MB, a few seconds).

One thing is changed in the copy: each peripheral register (`__IO uint32_t`) becomes a SimReg (sim/stm32/board/sim_reg.h),
so that the simulated microcontroller sees every read and write as the real one does (and the pointer to an ADC in its
handle a SimPtr, for the library reads it through a null pointer on the B-G431B-ESC1). No other line is changed."""
import os
import re
import shutil
import subprocess

REPO = "https://github.com/stm32duino/Arduino_Core_STM32"
TAG, SHA = "2.7.1", "08ab4549b71076c8fc80ee0b1d0e557f099e6e55"  # the version of PlatformIO's ststm32 19 and of the pins of targeted_stm32
F1 = "variants/STM32F1xx/F103R(C-D-E)T"
G4 = "variants/STM32G4xx/G431C(6-8-B)U_G441CBU"
PATHS = ["/cores/arduino/*.h", "/cores/arduino/pins_arduino.c", "/cores/arduino/stm32/*.h", "/cores/arduino/stm32/LL/", "/libraries/SrcWrapper/"]
for _f in ("F1", "G4"):
    PATHS += ["/system/Drivers/STM32%sxx_HAL_Driver/Inc/" % _f, "/system/Drivers/STM32%sxx_HAL_Driver/Src/" % _f,
              "/system/Drivers/CMSIS/Device/ST/STM32%sxx/Include/" % _f, "/system/STM32%sxx/" % _f]
PATHS += ["/%s/" % F1, "/%s/" % G4]

# the simulated boards. files: of the HAL (drivers of ST) and of the variant that are compiled
_HAL = ["adc", "adc_ex", "tim", "tim_ex", "rcc", "rcc_ex", "dma", "gpio"]
BOARDS = {
    "f103": {"family": "F1", "variant": F1, "defines": ["STM32F1xx", "STM32F103xE", "ARDUINO_GENERIC_F103RETX"],
             "variant_h": "variant_generic.h", "hal": _HAL,
             "sources": ["PeripheralPins.c", "variant_generic.cpp", "generic_clock.c"]},
    "g431": {"family": "G4", "variant": G4, "defines": ["STM32G4xx", "STM32G431xx", "ARDUINO_GENERIC_G431CBUX"],
             "variant_h": "variant_generic.h", "hal": _HAL + ["dma_ex", "opamp", "opamp_ex", "pwr_ex"],
             "sources": ["PeripheralPins.c", "variant_generic.cpp", "generic_clock.c"]},
    "esc1": {"family": "G4", "variant": G4, "defines": ["STM32G4xx", "STM32G431xx", "ARDUINO_B_G431B_ESC1", "HAL_OPAMP_MODULE_ENABLED"],
             "variant_h": "variant_B_G431B_ESC1.h", "hal": _HAL + ["dma_ex", "opamp", "opamp_ex", "pwr_ex"],
             "sources": ["PeripheralPins_B_G431B_ESC1.c", "variant_B_G431B_ESC1.cpp"]},
}


class NotFetched(Exception):
    """The code of ST could not be downloaded."""


def _git(args, cwd):
    subprocess.run(["git"] + args, cwd=cwd, check=True, capture_output=True)


def version():
    return "%s-5" % SHA[:12]  # last number: version of _prepare


def fetch(cache_dir):
    """Returns the folder of the prepared copy, downloaded the first time."""
    dest = os.path.join(cache_dir, "stm32-core-" + version())
    if os.path.isdir(dest):
        return dest
    part = "%s.%d.part" % (dest, os.getpid())
    os.makedirs(part)
    try:
        _git(["init", "-q"], part)
        _git(["remote", "add", "origin", REPO], part)
        _git(["config", "remote.origin.promisor", "true"], part)
        _git(["config", "remote.origin.partialclonefilter", "blob:none"], part)
        _git(["sparse-checkout", "set", "--no-cone"] + PATHS, part)
        _git(["fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", SHA], part)
        _git(["checkout", "-q", "FETCH_HEAD"], part)
        shutil.rmtree(os.path.join(part, ".git"))
        _prepare(part)
        if not os.path.isdir(dest):
            os.rename(part, dest)
    except subprocess.CalledProcessError as e:
        raise NotFetched("%s %s could not be downloaded: %s" % (REPO, TAG, e.stderr.decode(errors="replace").strip()[-300:])) from e
    finally:
        shutil.rmtree(part, ignore_errors=True)
    return dest


def _prepare(root):
    for d, _, files in os.walk(root):
        for f in files:
            if not f.endswith((".h", ".c", ".cpp")):
                continue
            path = os.path.join(d, f)
            with open(path, encoding="latin-1", newline="") as fh:
                text = fh.read()
            new = re.sub(r"\b__IO(\s+)uint32_t\b", r"SimReg\1", text)
            new = re.sub(r"register uint32_t \*pReg = \(uint32_t \*\)", "register SimReg *pReg = (SimReg *)", new)  # F1, same thing
            new = re.sub(r"\bADC_TypeDef(\s+)\*Instance;", r"SimPtr<ADC_TypeDef>\1Instance;", new)
            # compiled as C++, where a constant is private to its file unless it says otherwise
            new = re.sub(r"^WEAK const PinMap\b", "extern WEAK const PinMap", new, flags=re.M)
            if new != text:
                with open(path, "w", encoding="latin-1", newline="") as fh:
                    fh.write(new)


def flags(core, board, sim):
    """Include paths and defines, to put before those of the simulator."""
    b = BOARDS[board]
    fam = "STM32%sxx" % b["family"]
    j = lambda *x: os.path.join(core, *x)
    inc = [os.path.join(sim, "stm32", "board"), os.path.join(sim, "arduino"), j(b["variant"]), j("cores/arduino/stm32"), j("cores/arduino/stm32/LL"), j("system", fam),
           j("system/Drivers", fam + "_HAL_Driver", "Inc"), j("system/Drivers", fam + "_HAL_Driver", "Src"),
           j("system/Drivers/CMSIS/Device/ST", fam, "Include"), j("libraries/SrcWrapper/inc"), j("cores/arduino")]
    return [x for p in inc for x in ("-I", p)] + ["-D" + x for x in b["defines"]] + [
        "-DSIM_BOARD=\"%s\"" % board, "-DARDUINO_ARCH_STM32", "-DUSE_FULL_LL_DRIVER", "-DVARIANT_H=\"%s\"" % b["variant_h"], "-DBOARD_NAME=\"sim\""]


def sources(core, board):
    b = BOARDS[board]
    fam = "stm32%sxx" % b["family"].lower()
    j = lambda *x: os.path.join(core, *x)
    return [j("system/Drivers/%sxx_HAL_Driver/Src" % ("STM32" + b["family"]), "%s_hal_%s.c" % (fam, m)) for m in b["hal"]] + \
        [j(b["variant"], s) for s in b["sources"]] + [j("libraries/SrcWrapper/src/stm32", s) for s in ("pinmap.c", "PortNames.c")] + [j("cores/arduino/pins_arduino.c")]
