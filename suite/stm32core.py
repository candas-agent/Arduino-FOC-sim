"""The code of ST and of the STM32 Arduino core, for the tests that run the library's own STM32 code on simulated registers
(sim/stm32/board): fetched at run time from github.com/stm32duino/Arduino_Core_STM32 (BSD-3-Clause / Apache-2.0), the exact
version below, into .cache/. Only the few folders used are downloaded (about 200 MB, a few seconds).

One thing is changed in the copy: each peripheral register (`__IO uint32_t`) becomes a SimReg (sim/stm32/board/sim_reg.h),
so that the simulated microcontroller sees every read and write as the real one does (and the pointer to an ADC in its
handle a SimPtr, for the library reads it through a null pointer on the B-G431B-ESC1). No other line is changed."""
import os
import re
import shutil
import subprocess

REPO = "https://github.com/stm32duino/Arduino_Core_STM32"
# versions that can be played. The first one is that of PlatformIO's ststm32 19 and of the pins of targeted_stm32; the others with
# STM32_CORE=3.1.0 (docs/stm32.md). api: the commit of ArduinoCore-API (LGPL 2.1), a submodule since version 3
CORES = {"2.7.1": {"sha": "08ab4549b71076c8fc80ee0b1d0e557f099e6e55"},
         "3.1.0": {"sha": "649bedf3d616ec10b98700a07cb2dbe3e43d58cf", "api": "bce6000b5b1aaa6cc15374ecdc0ba5c80136e93c"}}
API_REPO = "https://github.com/stm32duino/ArduinoCore-API"
TAG = os.environ.get("STM32_CORE") or "2.7.1"
if TAG not in CORES:
    raise SystemExit("STM32_CORE=%s: not one of %s" % (TAG, ", ".join(CORES)))
SHA, MAJOR = CORES[TAG]["sha"], int(TAG.split(".")[0])
F1 = "variants/STM32F1xx/F103R(C-D-E)T"
G4 = "variants/STM32G4xx/G431C(6-8-B)U_G441CBU"
PATHS = ["/cores/arduino/*.h", "/cores/arduino/*.c", "/cores/arduino/*.cpp", "/libraries/SPI/src/", "/libraries/Wire/src/", "/libraries/IWatchdog/src/", "/cores/arduino/stm32/*.h", "/cores/arduino/stm32/LL/", "/libraries/SrcWrapper/"]
F4 = "variants/STM32F4xx/F446R(C-E)T"
F7 = "variants/STM32F7xx/F745Z(E-G)T_F746Z(E-G)(T-Y)_F750Z8T_F756ZG(T-Y)"
L4 = "variants/STM32L4xx/L475R(C-E-G)T_L476R(C-E-G)T_L486RGT"
H7 = "variants/STM32H7xx/H742Z(G-I)T_H743Z(G-I)T_H747A(G-I)I_H747I(G-I)T_H750ZBT_H753ZIT_H757AII_H757IIT"
F0 = "variants/STM32F0xx/F072R8T_F072RB(H-I-T)"
G0 = "variants/STM32G0xx/G071R(6-8)T_G071RB(I-T)_G081RB(I-T)"
F1C8 = "variants/STM32F1xx/F103C8T_F103CB(T-U)"
F3 = "variants/STM32F3xx/F303R(D-E)T"
F405 = "variants/STM32F4xx/F405RGT_F415RGT"
F411 = "variants/STM32F4xx/F411R(C-E)T"
G474 = "variants/STM32G4xx/" + ("G473R(B-C-E)T_G474R(B-C-E)T_G483RET_G484RET" if MAJOR < 3 else "G473R(B-C)T_G473RETx(Z)_G474R(B-C-E)T_G483RET_G484RET")
H72 = "variants/STM32H7xx/H723Z(E-G)T_H730ZBT_H733ZGT"
for _f in ("F0", "F1", "F3", "F4", "F7", "G0", "G4", "H7", "L4"):
    PATHS += ["/system/Drivers/STM32%sxx_HAL_Driver/Inc/" % _f, "/system/Drivers/STM32%sxx_HAL_Driver/Src/" % _f,
              "/system/Drivers/CMSIS/Device/ST/STM32%sxx/Include/" % _f, "/system/STM32%sxx/" % _f]
PATHS += ["/%s/" % v for v in (F0, F1, F1C8, F3, F4, F405, F411, F7, G0, G4, G474, H7, H72, L4)]

# the simulated boards. files: of the HAL (drivers of ST) and of the variant that are compiled
_HAL = ["adc", "adc_ex", "tim", "tim_ex", "rcc", "rcc_ex", "dma", "gpio", "spi", "i2c", "uart"]


_EX = {"F0": ["i2c_ex", "spi_ex", "uart_ex"], "F3": ["i2c_ex", "spi_ex", "uart_ex"], "G0": ["i2c_ex", "spi_ex", "uart_ex"], "F4": ["i2c_ex"], "F7": ["i2c_ex"], "G4": ["i2c_ex", "spi_ex", "uart_ex"], "H7": ["i2c_ex", "spi_ex", "uart_ex"], "L4": ["i2c_ex", "spi_ex", "uart_ex"]}  # files that only some families have


def _generic(family, variant, chip, board, more):
    return {"family": family, "variant": variant, "defines": ["STM32%sxx" % family, chip, board], "variant_h": "variant_generic.h",
            "hal": _HAL + more, "sources": ["PeripheralPins.c", "variant_generic.cpp", "generic_clock.c"]}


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
    "f072": _generic("F0", F0, "STM32F072xB", "ARDUINO_GENERIC_F072RBTX", []),
    "g071": _generic("G0", G0, "STM32G071xx", "ARDUINO_GENERIC_G071RBTX", ["pwr", "pwr_ex"]),
    "f446": _generic("F4", F4, "STM32F446xx", "ARDUINO_GENERIC_F446RETX", ["pwr", "pwr_ex"]),
    "f746": _generic("F7", F7, "STM32F746xx", "ARDUINO_GENERIC_F746ZGTX", ["pwr", "pwr_ex"]),
    "l476": _generic("L4", L4, "STM32L476xx", "ARDUINO_GENERIC_L476RGTX", ["pwr", "pwr_ex"]),
    "h723": _generic("H7", H72, "STM32H723xx", "ARDUINO_GENERIC_H723ZGTX", ["pwr", "pwr_ex"]),
    # other processors of families already there, with fewer or more timers and ADCs
    "f103c8": _generic("F1", F1C8, "STM32F103xB", "ARDUINO_GENERIC_F103C8TX", []),
    "f405": _generic("F4", F405, "STM32F405xx", "ARDUINO_GENERIC_F405RGTX", ["pwr", "pwr_ex"]),
    "f411": _generic("F4", F411, "STM32F411xE", "ARDUINO_GENERIC_F411RETX", ["pwr", "pwr_ex"]),
    "g474": _generic("G4", G474, "STM32G474xx", "ARDUINO_GENERIC_G474RETX", ["dma_ex", "opamp", "opamp_ex", "pwr_ex"]),
    "f303": _generic("F3", F3, "STM32F303xE", "ARDUINO_GENERIC_F303RETX", ["pwr", "pwr_ex"]),
    # not the generic board: it runs its buses at 480 MHz, twice the limit of the processor
    "h743": {"family": "H7", "variant": H7, "defines": ["STM32H7xx", "STM32H743xx", "ARDUINO_NUCLEO_H743ZI"], "variant_h": "variant_NUCLEO_H743ZI.h",
             "hal": _HAL + ["pwr", "pwr_ex"], "sources": ["PeripheralPins.c", "variant_NUCLEO_H743ZI.cpp"]},
}


def cortex_m0(board):
    """F0: Cortex-M0, G0: Cortex-M0+. No floating point unit, no division instruction, first Thumb instructions only."""
    return BOARDS[board]["family"] in ("F0", "G0")


def has_fpu(board):
    """F1: Cortex-M3, no floating point unit. The others are Cortex-M4 or M7."""
    return BOARDS[board]["family"] != "F1" and not cortex_m0(board)


class NotFetched(Exception):
    """The code of ST could not be downloaded."""


def _git(args, cwd):
    subprocess.run(["git"] + args, cwd=cwd, check=True, capture_output=True)


def version():
    return "%s-24" % SHA[:12]  # last number: version of _prepare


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
        if "api" in CORES[TAG]:
            api = os.path.join(part, "cores", "arduino", "api")
            os.makedirs(api, exist_ok=True)
            _git(["init", "-q"], api)
            _git(["fetch", "-q", "--depth", "1", API_REPO, CORES[TAG]["api"]], api)
            _git(["checkout", "-q", "FETCH_HEAD"], api)
            shutil.rmtree(os.path.join(api, ".git"))
        _prepare(part)
        if not os.path.isdir(dest):
            os.rename(part, dest)
    except subprocess.CalledProcessError as e:
        raise NotFetched("%s %s could not be downloaded: %s" % (REPO, TAG, e.stderr.decode(errors="replace").strip()[-300:])) from e
    finally:
        shutil.rmtree(part, ignore_errors=True)
    return dest


def _prepare(root):
    for f in ("Arduino.h", "Print.h", "Stream.h", "WString.h", "wiring_time.h"):  # those of sim/stm32/board take their place
        if MAJOR < 3 or f == "Arduino.h":
            os.remove(os.path.join(root, "cores", "arduino", f))
    if MAJOR >= 3:
        _prepare_api(os.path.join(root, "cores", "arduino"))
    for d, _, files in os.walk(root):
        for f in files:
            if not f.endswith((".h", ".c", ".cpp")):
                continue
            path = os.path.join(d, f)
            with open(path, encoding="latin-1", newline="") as fh:
                text = fh.read()
            new = re.sub(r"\b__IO(\s+)uint32_t\b", r"SimReg\1", text)
            new = re.sub(r"\b__IO const uint32_t\b", "const SimReg", new)
            new = re.sub(r"\buint32_t(\s+)__IO\b", r"SimReg\1", new)  # H7, same thing
            new = re.sub(r"register uint32_t \*pReg = \(uint32_t \*\)", "register SimReg *pReg = (SimReg *)", new)  # F1, same thing
            new = new.replace("volatile uint32_t *CRxRegister;", "SimReg *CRxRegister;")  # F1, same thing
            new = re.sub(r"\bADC_TypeDef(\s+)\*Instance;", r"SimPtr<ADC_TypeDef>\1Instance;", new)
            new = re.sub(r"\bTIM_TypeDef(\s+)\*Instance;", r"SimPtr<TIM_TypeDef>\1Instance;", new)
            new = re.sub(r"\bI2C_TypeDef(\s+)\*Instance;", r"SimPtr<I2C_TypeDef>\1Instance;", new)  # Wire.setClock() before Wire.begin()
            new = new.replace("(__IO uint8_t *)ACR_BYTE0_ADDRESS", "(SimReg *)ACR_BYTE0_ADDRESS")  # F4: wait states of the flash
            # compiled as C++, where a constant is private to its file unless it says otherwise
            new = re.sub(r"^WEAK const PinMap\b", "extern WEAK const PinMap", new, flags=re.M)
            if f == "timer.c":  # an address is no constant in C++
                new = re.sub(r"\bcase \(uint32_t\)(TIM\d+):", r"case \1_BASE:", new)
            if f == "twi.c":  # Wire.setClock() before Wire.begin(): the clock is 0, and a division by 0 gives 0 on these processors
                new = new.replace("uint32_t valid_timing_nbr = 0;", "uint32_t valid_timing_nbr = 0;\n  if (!clkSrcFreq) return 0;", 1)
            if f in ("HardwareSerial.h", "HardwareSerial.cpp", "Serial.h", "Serial.cpp"):  # the simulator has a class of this name, the output of the tests
                new = re.sub(r"\b%s\b(?!\.h)" % ("Uart" if MAJOR >= 3 else "HardwareSerial"), "CoreSerial", new)
                # loops that wait for an interrupt by looking at the memory only: time must pass there
                new = re.sub(r"(int CoreSerial::available\w*\(void\)\n\{)", r"\1\n  simWaitTurn();", new)
                new = new.replace("while ((_serial.tx_head != _serial.tx_tail)) {", "while ((_serial.tx_head != _serial.tx_tail)) {\n      simWaitTurn();")
            # L4, registers of the USART in 16 bits followed by 16 bits not used
            new = re.sub(r"__IO uint16_t (RDR|TDR|RQR|GTPR);([^\n]*)\n\s*uint16_t\s+RESERVED\w*;", r"SimReg \1;\2\n", new)
            if f == "uart.c":  # for the low-power serial port, not simulated
                new = '#include "clock.h"\n' + new
                if MAJOR >= 3:  # G0, G4, H7: the core does not find the clock (its `#if defined(UART_CLOCKSOURCE_PCLK1)` tests a value of an enum), and a division by 0
                    new = new.replace("uint32_t freq = uart_get_clock_source_freq(huart);", "uint32_t freq = uart_get_clock_source_freq(huart);\n  if (!freq) return prescaler;")
            if "_spi." in f:  # data written by the byte
                new = re.sub(r"\b__IO uint8_t(\s*)\*", r"SimReg8\1*", new)
                new = re.sub(r"\b__IO const uint8_t(\s*)\*", r"SimReg8\1*", new)
            if f == "wiring_pulse.cpp":
                new = re.sub(r"\b__IM uint32_t(\s*)\*", r"SimReg\1*", new)
            if MAJOR >= 3 and f == "Wire.h":
                new = re.sub(r"\boverride\b", "", new)
            if new != text:
                with open(path, "w", encoding="latin-1", newline="") as fh:
                    fh.write(new)


def _prepare_api(arduino):
    """Since version 3, the classes and the functions of Arduino come from ArduinoCore-API. Only the interfaces of the buses and the types of the
    pins are kept: the rest (text, time, `setup()`...) is that of the simulator."""
    api = os.path.join(arduino, "api")
    with open(os.path.join(api, "HardwareSerial.h"), encoding="latin-1") as fh:  # data bits, parity
        serial = "\n".join(re.findall(r"^#define SERIAL_[^\n]*", fh.read(), flags=re.M))
    for f in os.listdir(api):
        path = os.path.join(api, f)
        if f not in ("Common.h", "Compat.h", "HardwareI2C.h", "HardwareSPI.h", "itoa.h", "deprecated-avr-comp"):
            shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)
    def edit(path, *changes):
        with open(path, encoding="latin-1", newline="") as fh:
            text = fh.read()
        for old, new in changes:
            text, n = re.subn(old, new, text, flags=re.M | re.S)
            if not n:
                raise SystemExit("%s: %r not found, this version of the STM32 Arduino core is not supported" % (path, old))
        with open(path, "w", encoding="latin-1", newline="") as fh:
            fh.write(text)
    edit(os.path.join(api, "Common.h"),
         (r"^void yield\(void\);", ""), (r"^void init\(void\);.*?(?=#ifdef EXTENDED_PIN_MODE)", ""),
         (r"^unsigned long millis\(void\);.*?(?=unsigned long pulseIn\()", ""), (r"^void setup\(void\);\nvoid loop\(void\);", ""),
         (r"^#ifdef __cplusplus\n  template<class T, class L>.*?(?=#ifdef __cplusplus\n\n/\* C\+\+ prototypes)", ""),
         (r"^// WMath prototypes.*?(?=#endif // __cplusplus)", ""))
    edit(os.path.join(arduino, "wiring.h"), (r'^ *#include "WSerial.h"$', ""))
    edit(os.path.join(arduino, "Serial.h"), (r'^#include "HardwareSerial.h"$', lambda m: serial), (r"\boverride\b", ""), (r": public arduino::HardwareSerial\b", ": public Stream"))


def flags(core, board, sim):
    """Include paths and defines, to put before those of the simulator."""
    b = BOARDS[board]
    fam = "STM32%sxx" % b["family"]
    j = lambda *x: os.path.join(core, *x)
    inc = [os.path.join(sim, "stm32", "board"), j("libraries/SPI/src"), j("libraries/SPI/src/utility"), j("libraries/Wire/src"), j("libraries/Wire/src/utility"), j("libraries/IWatchdog/src"), os.path.join(sim, "arduino"), j(b["variant"]), j("cores/arduino/stm32"), j("cores/arduino/stm32/LL"), j("system", fam),
           j("system/Drivers", fam + "_HAL_Driver", "Inc"), j("system/Drivers", fam + "_HAL_Driver", "Src"),
           j("system/Drivers/CMSIS/Device/ST", fam, "Include"), j("libraries/SrcWrapper/inc"), j("libraries/SrcWrapper/inc/LL"), j("cores/arduino")]
    return [x for p in inc for x in ("-I", p)] + ["-D" + x for x in b["defines"]] + [
        "-DSIM_BOARD=\"%s\"" % board, "-DARDUINO_ARCH_STM32", "-DHAL_DAC_MODULE_DISABLED", "-DHAL_UART_MODULE_ENABLED", "-DHAVE_HWSERIAL2", "-DSIM_STM32_CORE=%d" % MAJOR, *(["-DUSE_HAL_DRIVER", "-DEXTENDED_PIN_MODE"] if MAJOR >= 3 else []), "-DUSE_FULL_LL_DRIVER", "-DVARIANT_H=\"%s\"" % b["variant_h"], "-DBOARD_NAME=\"sim\""]


def sources(core, board):
    b = BOARDS[board]
    fam = "stm32%sxx" % b["family"].lower()
    j = lambda *x: os.path.join(core, *x)
    return [j("system/Drivers/%sxx_HAL_Driver/Src" % ("STM32" + b["family"]), "%s_hal_%s.c" % (fam, m)) for m in b["hal"] + _EX.get(b["family"], [])] + \
        [j(b["variant"], s) for s in b["sources"]] + [j("libraries/SrcWrapper/src/stm32", s) for s in ("pinmap.c", "PortNames.c", "analog.cpp", "timer.c", "interrupt.cpp", "uart.c")] + [j("libraries/SrcWrapper/src/HardwareTimer.cpp")] + \
        [j("cores/arduino", s) for s in ("pins_arduino.c", "wiring_analog.c", "wiring_digital.c", "WInterrupts.cpp", "wiring_pulse.cpp", "Serial.cpp" if MAJOR >= 3 else "HardwareSerial.cpp")] + \
        [j("libraries", s) for s in ("SPI/src/SPI.cpp", "SPI/src/utility/spi_com.c", "Wire/src/Wire.cpp", "Wire/src/utility/twi.c", "IWatchdog/src/IWatchdog.cpp")]
