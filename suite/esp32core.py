"""The code of Espressif, for the tests that run the library's own ESP32 code on simulated registers (sim/esp32): fetched at
run time from github.com/espressif/esp-idf (Apache-2.0), the exact version below, into .cache/. Only the few folders used are
downloaded (a few seconds). Its drivers of the two PWM peripherals (MCPWM, LEDC) are compiled as they are; the Arduino functions
of the ESP32 are imitated (sim/esp32/mcu.cpp).

Two things are changed in the copy. Each function that writes to the registers of a PWM peripheral (mcpwm_ll.h, ledc_ll.h) first
says so to the simulated microcontroller, which then sees it as the real one does. The macros that read and write a register by
its address (soc.h) call the simulated microcontroller. No other line is changed."""
import os
import re
import shutil
import subprocess

from stm32core import NotFetched, _git

REPO = "https://github.com/espressif/esp-idf"
TAG, SHA = "v5.5.1", "9d5ecb2edeb901c879b131e2b6a57b97e6ea4665"  # the one of the Arduino core 3.3
CHIPS = {"esp32": ("mcpwm", "ledc"), "esp32s3": ("mcpwm",), "esp32c3": ("ledc",), "esp32c6": ("mcpwm",)}  # PWM peripherals simulated
PATHS = ["/components/%s/" % x for x in (
    "esp_driver_mcpwm/include", "esp_driver_mcpwm/src", "esp_driver_ledc/include", "esp_driver_ledc/src", "esp_driver_gpio/include",
    "hal/include", "hal/platform_port/include", "soc/include", "esp_common/include", "esp_hw_support/include", "esp_rom/include")] + \
    ["/components/hal/mcpwm_hal.c", "/components/hal/ledc_hal.c", "/components/hal/ledc_hal_iram.c"] + \
    ["/components/%s/" % x % c for c in CHIPS for x in ("hal/%s/include", "soc/%s", "esp_rom/%s/include")]

# the simulated boards. chip: folder of Espressif; defines: options of the library
BOARDS = {
    "esp32": {"chip": "esp32", "defines": []},
    "esp32s3": {"chip": "esp32s3", "defines": []},
    "esp32c3": {"chip": "esp32c3", "defines": []},  # no MCPWM: the library takes the LEDC by itself
    "esp32c6": {"chip": "esp32c6", "defines": []},
    "esp32_ledc": {"chip": "esp32", "defines": ["SIMPLEFOC_ESP32_USELEDC"]},  # the driver of the chips without MCPWM
    "esp32_softdt": {"chip": "esp32", "defines": ["SIMPLEFOC_ESP32_HW_DEADTIME=false"]},  # 6PWM: dead time made by the duty cycles
}


def uses_ledc(board):
    """The library makes the PWM with the LEDC: it is asked to, or the chip has no MCPWM."""
    return "SIMPLEFOC_ESP32_USELEDC" in BOARDS[board]["defines"] or "mcpwm" not in CHIPS[BOARDS[board]["chip"]]


def version():
    return "%s-2" % SHA[:12]  # last number: version of _prepare


def fetch(cache_dir):
    """Returns the folder of the prepared copy, downloaded the first time."""
    dest = os.path.join(cache_dir, "esp-idf-" + version())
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


def _edit(path, change):
    with open(path) as f:
        text = f.read()
    new = change(text)
    if new == text:
        raise ValueError("%s: nothing to change" % path)
    with open(path, "w") as f:
        f.write(new)


# SIM_REGISTERS: sim/esp32/idf/sim_registers.h. The registers are up to date before the function, what it wrote is taken after it
def _touch(text, kind, name):
    text = re.sub(r"(\n(?:__attribute__\(\(always_inline\)\)\s*)?static inline [^;{}]*\(%s \*%s\b[^;{}]*\)\n\{)" % (kind, name),
                  r"\1 SIM_REGISTERS(%s);" % name, text)
    return text.replace("#pragma once\n", '#pragma once\n#include "sim_registers.h"\n', 1)


def _prepare(root):
    j = lambda *x: os.path.join(root, "components", *x)
    for c, pwm in CHIPS.items():
        if "mcpwm" in pwm:
            _edit(j("hal", c, "include", "hal", "mcpwm_ll.h"), lambda t: _touch(t, "mcpwm_dev_t", "mcpwm"))
        if "ledc" in pwm:
            _edit(j("hal", c, "include", "hal", "ledc_ll.h"), lambda t: _touch(t, "ledc_dev_t", "hw"))
        _edit(j("soc", c, "include", "soc", "soc.h"), lambda t: t + '\n#include "sim_soc.h"\n')


def flags(core, board, sim):
    """Include paths and defines, to put before those of the simulator."""
    c = BOARDS[board]["chip"]
    j = lambda *x: os.path.join(core, "components", *x)
    inc = [os.path.join(sim, "esp32"), os.path.join(sim, "esp32", "idf"), os.path.join(sim, "arduino"),
           j("esp_driver_mcpwm/include"), j("esp_driver_ledc/include"), j("esp_driver_gpio/include"), j("soc", c, "include"), j("soc", c, "register"),
           j("soc/include"), j("hal", c, "include"), j("hal/include"), j("hal/platform_port/include"), j("esp_common/include"),
           j("esp_hw_support/include"), j("esp_rom", c, "include"), j("esp_rom/include")]
    return [x for p in inc for x in ("-I", p)] + ["-D" + x for x in BOARDS[board]["defines"]] + [
        "-DSIM_BOARD=\"%s\"" % board, "-DSIM_ESP32", "-DSIM_%s" % c.upper()] + (["-DSIM_LEDC"] if uses_ledc(board) else []) + ["-DARDUINO_ARCH_ESP32"]


def sources(core, board):
    c = BOARDS[board]["chip"]
    j = lambda *x: os.path.join(core, "components", *x)
    if uses_ledc(board):
        return [j("esp_driver_ledc/src/ledc.c"), j("hal/ledc_hal.c"), j("hal/ledc_hal_iram.c"), j("soc", c, "ledc_periph.c"), j("soc", c, "gpio_periph.c")]
    return [j("esp_driver_mcpwm/src/mcpwm_%s.c" % x) for x in ("timer", "oper", "cmpr", "gen", "com")] + \
        [j("hal/mcpwm_hal.c"), j("soc", c, "mcpwm_periph.c"), j("soc", c, "gpio_periph.c")]
