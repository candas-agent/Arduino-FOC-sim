"""The code of GigaDevice and of the GD32 Arduino core, for the tests that run the GD32 code of a version of the library that has some
(not the library itself) on simulated registers: fetched at run time from
github.com/CommunityGD32Cores/ArduinoCore-GD32 (LGPL-2.1, and BSD-3-Clause for the drivers of GigaDevice), the exact version below,
into .cache/. Only the few folders used are downloaded (a few seconds).

The simulated peripherals are those of sim/stm32/board/mcu.cpp: the ones of the GD32F130 are at the same addresses as on an STM32F0, and
their registers are laid out as on an STM32F0 (pins, clocks, serial port) or an STM32F1 (ADC, I2C, SPI, timers). See sim/gd32/chip.h.

What is changed in the copy: each register becomes a SimReg (sim/stm32/board/sim_reg.h), the loops that look at the memory only
let the time pass, the class HardwareSerial is called CoreSerial, and a few lines of C that are not C++ are written in C++."""
import os
import re
import shutil
import subprocess

from stm32core import NotFetched, _git

REPO = "https://github.com/CommunityGD32Cores/ArduinoCore-GD32"
SHA = "c6c5e463129cebb578c244c170c2df7422a91a95"  # main, 06/09/2025
SYSTEM = "system/GD32F1x0_firmware"
VARIANT = "variants/GD32F130C8_GENERIC"
PATHS = ["/cores/arduino/", "/libraries/SPI/", "/libraries/Wire/", "/%s/" % VARIANT, "/%s/" % SYSTEM]

BOARDS = {"gd32f130": {"defines": ["GD32F1x0", "GD32F130_150", "ARDUINO_GD32F130C8_GENERIC"]}}


def version():
    return "%s-7" % SHA[:12]  # last number: version of _prepare


def fetch(cache_dir):
    """Returns the folder of the prepared copy, downloaded the first time."""
    dest = os.path.join(cache_dir, "gd32-core-" + version())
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
        raise NotFetched("%s %s could not be downloaded: %s" % (REPO, SHA[:12], e.stderr.decode(errors="replace").strip()[-300:])) from e
    finally:
        shutil.rmtree(part, ignore_errors=True)
    return dest


def _prepare(root):
    core = os.path.join(root, "cores", "arduino")
    shutil.rmtree(os.path.join(core, "api"))  # the Arduino classes of the simulator take their place (sim/gd32/board)
    os.remove(os.path.join(core, "Arduino.h"))
    for d, _, files in os.walk(root):
        for f in files:
            if not f.endswith((".h", ".c", ".cpp")):
                continue
            path = os.path.join(d, f)
            with open(path, encoding="latin-1", newline="") as fh:
                text = fh.read()
            new = text
            if f == "gd32f1x0.h":
                new = new.replace("(*(volatile uint32_t *)(uint32_t)(addr))", "(*(SimReg *)(uint32_t)(addr))")
            if f.endswith((".c", ".cpp")):  # "I2C_STAT0(x);" reads the register in C; in C++ it must be asked for
                new = re.sub(r"^(\s+)([A-Z]\w*_(?:STAT\d?|DATA|CTL\d)\(\w+\));", r"\1(void)(uint32_t)\2;", new, flags=re.M)
            if f == "PeripheralPins.c":  # compiled as C++, where a constant is private to its file unless it says otherwise
                new = re.sub(r"^const (PinMap|int)\b", r"extern const \1", new, flags=re.M)
            if f == "timer.c":  # no such thing in C++
                new = re.sub(r"\.captureInterruptHandle\[0\] = (\w+),(\s*\.captureInterruptHandle\[\d\] = \w+,?)+", r".captureInterruptHandle = {\1, \1, \1, \1}", new)
                new = new.replace(",\n    .writeCycleValue = PWM_writeCyclevalue", "")
                new = new.replace("    .enablePWMIT     =", "    .writeCycleValue = PWM_writeCyclevalue,\n    .enablePWMIT     =")
                new = new.replace("rcu_clock_freq_enum timerclkSrc =  NC;", "rcu_clock_freq_enum timerclkSrc = (rcu_clock_freq_enum) NC;")
            if f == "systick.c":  # waiting loops see the time through it
                new = new.replace('__attribute__((weak, alias("noOsSystickHandler")));', "{}")
                new = re.sub(r"return\s+gd_ticks;", "simWaitTurn();\n    return gd_ticks;", new)
            if f == "pinmap.c":  # a number past the end of the table: what the processor then reads is not known
                new = new.replace("gpio_af_set(gpio, GD_GPIO_AF[af], gd_pin);", "gpio_af_set(gpio, simAlternate(pin, af, mode), gd_pin);")
            if f == "analog.cpp":  # see simSlowFlash() in sim/gd32/chip.h
                new = new.replace("while (!adc_flag_get(ADC_FLAG_EOC));", "simSlowFlash();\n    while (!adc_flag_get(ADC_FLAG_EOC));")
            if f == "wiring_pulse.cpp":
                new = new.replace("__IO uint32_t *portIn", "SimReg *portIn")
            if "HardwareSerial" in f:
                new = re.sub(r"\bHardwareSerial\b(?!\.h)", "CoreSerial", new)
                new = re.sub(r"^#define Serial Serial\d", "", new, flags=re.M)  # Serial is the output of the tests
                # loops that wait for an interrupt by looking at the memory only: time must pass there
                new = re.sub(r"(int CoreSerial::available\w*\(void\)\s*\{)", r"\1\n    simWaitTurn();", new)
                new = re.sub(r"(while \(\(_serial\.tx_head != _serial\.tx_tail\)\) \{|while \(_serial\.tx_tail == nextWrite\) \{)", r"\1 simWaitTurn();", new)
                new = new.replace("while ((_serial.tx_state & OP_STATE_BUSY) != 0);", "while ((_serial.tx_state & OP_STATE_BUSY) != 0) simWaitTurn();")
            if f.endswith(".c") and d.startswith(core):  # compiled as C++ for the registers; the interrupts keep their names
                new = re.sub(r"^void (?=\w+_(?:IRQ)?Handler\()", 'extern "C" void ', new, flags=re.M)
            if new != text:
                with open(path, "w", encoding="latin-1", newline="") as fh:
                    fh.write(new)


def flags(core, board, sim):
    """Include paths and defines, to put before those of the simulator."""
    j = lambda *x: os.path.join(core, *x)
    inc = [os.path.join(sim, "gd32", "board"), j("libraries/SPI/src"), j("libraries/Wire/src"), os.path.join(sim, "arduino"), os.path.join(sim, "stm32", "board"),
           j(VARIANT), j("cores/arduino"), j("cores/arduino/gd32"), j(SYSTEM, "CMSIS/GD/GD32F1x0/Include"), j(SYSTEM, "GD32F1x0_standard_peripheral/Include")]
    return [x for p in inc for x in ("-I", p)] + ["-D" + x for x in BOARDS[board]["defines"]] + [
        "-DSIM_BOARD=\"%s\"" % board, "-DARDUINO_ARCH_GD32", "-DUSE_STDPERIPH_DRIVER"]


def sources(core, board):
    j = lambda *x: os.path.join(core, *x)
    return [j(SYSTEM, "GD32F1x0_standard_peripheral/Source", "gd32f1x0_%s.c" % m) for m in
            ("adc", "dac", "dbg", "dma", "exti", "fwdgt", "gpio", "i2c", "misc", "rcu", "spi", "syscfg", "timer", "usart")] + \
        [j(SYSTEM, "CMSIS/GD/GD32F1x0/Source/system_gd32f1x0.c"), j(VARIANT, "PeripheralPins.c"), j(VARIANT, "variant.cpp")] + \
        [j("cores/arduino/gd32", s) for s in ("gpio_interrupt.c", "pinmap.c", "pins_arduino.c", "systick.c", "timer.c", "uart.c")] + \
        [j("cores/arduino", s) for s in ("analog.cpp", "pwm.cpp", "HardwareSerial.cpp", "HardwareSerial2.cpp", "WInterrupts.cpp", "wiring_analog.c", "wiring_digital.c", "wiring_pulse.cpp")] + \
        [j("libraries", s) for s in ("SPI/src/SPI.cpp", "SPI/src/utility/drv_spi.c", "Wire/src/Wire.cpp", "Wire/src/utility/twi.cpp")]
